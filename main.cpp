#include <Arduino.h>
#include <esp_arduino_version.h>
#include <TFT_eSPI.h>
#include <NimBLEDevice.h>
#include <Preferences.h>
#include "EmojiArt.h"
#if __has_include("Italianno32.h")
#include "Italianno32.h"  // Exports Italianno32, a printable-ASCII GFXfont.
#define SCRIPT_FONT 1
#endif

// Service UUID:        443f8200-5594-4ccd-9965-99b9aa52e411
// Characteristic UUID: 443f8201-5594-4ccd-9965-99b9aa52e411
constexpr char serviceId[] = "443f8200-5594-4ccd-9965-99b9aa52e411";
constexpr char valueId[] = "443f8201-5594-4ccd-9965-99b9aa52e411";
constexpr int backlight = 4, maxWrite = 200;
TFT_eSPI tft;
TFT_eSprite sprite(&tft);
Preferences prefs;
NimBLECharacteristic* characteristic;
struct Mode { const char* name; uint32_t bg, fg; };
constexpr Mode modes[] = {
  {"dark",0,0xffffff}, {"pink",0xffa6cc,0}, {"blue",0x8bc9f1,0},
  {"green",0xb5db8f,0}, {"purple",0xcda9ed,0}, {"yellow",0xffd77c,0},
  {"orange",0xffbc85,0}, {"white",0xffffff,0},
  {"pinkfont",0,0xffc8e1}, {"yellowfont",0,0xffe500}
};
uint8_t mode = 0;
String text = "HairClip";
uint16_t bg, fg;
int w, h, lineWidth, glyphHeight, glyphTop, textSize, baseline, offset;
struct Item { int x, width; uint8_t ascii; const uint16_t* icon; };
Item items[maxWrite];
size_t count;
bool on = true, dirty = true, waking = false, spriteOK;
uint32_t wakeAt, lastFrame;

// FIFO: Bluetooth task copies bytes only. loop() owns parsing and flash writes.
struct Message { uint16_t len; char data[maxWrite]; };
constexpr unsigned depth = 16;
Message inbox[depth];
unsigned head, tail, queued;
portMUX_TYPE inboxLock = portMUX_INITIALIZER_UNLOCKED;
portMUX_TYPE readLock = portMUX_INITIALIZER_UNLOCKED;
char readback[maxWrite + 16];
size_t readLen;
class Callbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo&) override {
    auto value = c->getValue();
    if(value.size() > maxWrite) return;
    portENTER_CRITICAL(&inboxLock);
    if(queued < depth) {
      auto& m = inbox[tail];
      m.len = value.size();
      memcpy(m.data,value.data(),m.len);
      tail = (tail+1)%depth;
      ++queued;
    }
    portEXIT_CRITICAL(&inboxLock);
  }
  void onRead(NimBLECharacteristic* c, NimBLEConnInfo&) override {
    char snapshot[sizeof readback];
    portENTER_CRITICAL(&readLock);
    size_t len = readLen;
    memcpy(snapshot,readback,len);
    portEXIT_CRITICAL(&readLock);
    c->setValue(reinterpret_cast<const uint8_t*>(snapshot),len);
  }
} callbacks;

bool pop(Message& m) {
  portENTER_CRITICAL(&inboxLock);
  bool got = queued != 0;
  if(got) { m = inbox[head]; head = (head+1)%depth; --queued; }
  portEXIT_CRITICAL(&inboxLock);
  return got;
}
uint32_t decode(const char*& p, const char* end) {
  uint32_t a = uint8_t(*p++);
  if(a < 128) return a;
  int n = a>=0xc2 && a<=0xdf ? 1 : a>=0xe0 && a<=0xef ? 2 : a>=0xf0 && a<=0xf4 ? 3 : 0;
  if(!n || end-p<n) return 0xfffd;
  uint32_t cp = a & (0x7f >> (n+1));
  for(int i=0;i<n;++i) {
    uint8_t b = p[i];
    if((b&0xc0)!=0x80) return 0xfffd;
    cp = (cp<<6)|(b&63);
  }
  p += n;
  if(cp < (n==1?0x80:n==2?0x800:0x10000) || cp>0x10ffff || (cp>=0xd800 && cp<=0xdfff)) return 0xfffd;
  return cp;
}
bool space(uint32_t cp) {
  return cp==32 || (cp>=9 && cp<=13) || cp==0x85 || cp==0xa0 || cp==0x1680 ||
         (cp>=0x2000 && cp<=0x200a) || cp==0x2028 || cp==0x2029 || cp==0x202f || cp==0x205f || cp==0x3000;
}
String trim(const String& s) {
  auto p = s.c_str();
  auto end = p+s.length(), first=end, last=end;
  while(p<end) {
    auto start=p;
    if(!space(decode(p,end))) { if(first==end) first=start; last=p; }
  }
  return s.substring(first-s.c_str(),last-s.c_str());
}
uint16_t rgb(uint32_t c) { return tft.color565(c>>16,c>>8,c); }
// Interpret shortcodes only for display; keep the original BLE text intact.
uint32_t displayCodepoint(const char*& p, const char* end) {
  static constexpr struct { const char* code; uint32_t cp; } codes[] = {
    {"<3",0x1f5a4}, {":heart eyes:",0x1f63b}, {":pray:",0x1f64f},
    {":celebrate:",0x1f389}, {":heartface:",0x1f970}, {"*fir*",0x1f525},
    {"b)",0x1f60e}, {"*pout*",0x1f97a}, {"*star*",0x2b50},
    {":bot:",0x1f916}, {"*bigeyes*",0x1faea}, {":tired:",0x1f971},
    {":drained:",0x1fae9}, {":happycat:",0x1f63a}, {":hearthand:",0x1faf6},
  };
  for (const auto& entry : codes) {
    auto q=p;
    auto code=entry.code;
    while (*code && q<end) {
      char c=*q;
      if (c>='A' && c<='Z') c += 'a'-'A';
      if (c!=*code) break;
      ++q; ++code;
    }
    if (!*code) { p=q; return entry.cp; }
  }
  return decode(p,end);
}
void layout() {
  auto m=modes[mode];
  bg=rgb(m.bg);
  unsigned luma=299*(m.bg>>16)+587*((m.bg>>8)&255)+114*(m.bg&255);
  fg=rgb(m.fg ? m.fg : luma>=128000 ? 0 : 0xffffff);
  count=0;
  int x=0, left=0, right=0;
  auto p=text.c_str(); auto end=p+text.length();
  while(p<end && count<maxWrite) {
    auto cp=displayCodepoint(p,end);
    const auto* icon=emoji(cp);
    if(!icon && (cp<32 || cp>126)) continue; // Includes VS16, ZWJ and skin-tone modifiers.
    int advance=icon ? glyphHeight+2 : 6*textSize;
    int a=x, b=x+advance;
#ifdef SCRIPT_FONT
    if(!icon) {
      auto g=Italianno32.glyph[cp-32];
      advance=g.xAdvance;
      a=x+g.xOffset;
      b=max(x+advance,a+g.width);
    }
#endif
    items[count++]={x,advance,uint8_t(cp),icon};
    left=min(left,a); right=max(right,b);
    x+=advance;
  }
  for(size_t i=0;i<count;++i) items[i].x-=left;
  lineWidth=right-left;
  offset=0; lastFrame=millis(); dirty=true;
}
void commit(bool save) {
  String state=String(modes[mode].name)+" "+text;
  if(save && prefs.getString("state")!=state) prefs.putString("state",state);
  portENTER_CRITICAL(&readLock);
  readLen=state.length();
  memcpy(readback,state.c_str(),readLen);
  portEXIT_CRITICAL(&readLock);
  layout();
}
void apply(const String& raw) {
  String msg=trim(raw);
  auto p=msg.c_str(), end=p+msg.length();
  unsigned split=msg.length(), rest=split;
  while(p<end) {
    auto start=p;
    if(space(decode(p,end))) { split=start-msg.c_str(); rest=p-msg.c_str(); break; }
  }
  String word=msg.substring(0,split);
  for(unsigned i=0;i<sizeof modes/sizeof *modes;++i) {
    if(word.equalsIgnoreCase(modes[i].name)) {
      mode=i;
      if(rest<msg.length()) text=trim(msg.substring(rest));
      return;
    }
  }
  text=msg;
}
void drawLine(int origin) {
  for(size_t i=0;i<count;++i) {
    const Item& item=items[i];
    int x=origin+item.x;
    if(item.icon) {
      if(x+glyphHeight<=0 || x>=w) continue;
      for(int row=0;row<8;++row) for(int col=0;col<8;++col) {
        auto color=item.icon[row*8+col];
        if(color==0xf81f) continue;
        int a=col*glyphHeight/8, b=row*glyphHeight/8;
        sprite.fillRect(x+a,glyphTop+b,(col+1)*glyphHeight/8-a,(row+1)*glyphHeight/8-b,color);
      }
    } else {
      if(x < -h || x > w+h) continue;
#ifdef SCRIPT_FONT
      sprite.drawChar(item.ascii,x,baseline);
#else
      sprite.drawChar(x,glyphTop,item.ascii,fg,bg,textSize);
#endif
    }
  }
}
void render() {
  if(!spriteOK) return;
  sprite.fillSprite(bg);
  sprite.setTextColor(fg,bg);
  if(lineWidth<=w) drawLine((w-lineWidth)/2);
  else { drawLine(-offset); drawLine(lineWidth+w/2-offset); }
  sprite.pushSprite(0,0);
}
void brightness(bool enabled) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(backlight,enabled?128:0);
#else
  ledcWrite(0,enabled?128:0);
#endif
}
struct Button {
  int pin;
  bool raw=false, stable=false;
  uint32_t changed=0;
  explicit Button(int p):pin(p) {}
  bool pressed(uint32_t now) {
    bool sample=digitalRead(pin)==LOW;
    if(sample!=raw) { raw=sample; changed=now; }
    if(raw!=stable && now-changed>=50) { stable=raw; return stable; }
    return false;
  }
} leftButton(0), rightButton(35);
void setup() {
  setCpuFrequencyMhz(80);
  pinMode(0,INPUT_PULLUP); pinMode(35,INPUT);
  pinMode(backlight,OUTPUT); digitalWrite(backlight,LOW);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(backlight,5000,8);
#else
  ledcSetup(0,5000,8); ledcAttachPin(backlight,0);
#endif
  brightness(false);
  tft.init();
  tft.setRotation(1);
  w=tft.width(); h=tft.height();
  spriteOK=sprite.createSprite(w,h)!=nullptr;
  sprite.setTextWrap(false,false);
#ifdef SCRIPT_FONT
  sprite.setFreeFont(&Italianno32);
  int top=0, bottom=0;
  for(int i=0;i<95;++i) {
    const auto& g=Italianno32.glyph[i];
    top=min(top,int(g.yOffset)); bottom=max(bottom,int(g.yOffset)+g.height);
  }
  glyphHeight=bottom-top; glyphTop=(h-glyphHeight)/2; baseline=glyphTop-top;
#else
  sprite.setTextFont(1);
  textSize=min(7,h/8); sprite.setTextSize(textSize);
  glyphHeight=8*textSize; glyphTop=(h-glyphHeight)/2;
#endif
  prefs.begin("hairclip",false);
  String state=prefs.getString("state","dark HairClip");
  int sep=state.indexOf(' ');
  if(sep>=0) {
    String name=state.substring(0,sep);
    for(unsigned i=0;i<sizeof modes/sizeof *modes;++i) if(name==modes[i].name) mode=i;
    text=state.substring(sep+1,sep+1+maxWrite);
  }
  commit(false);
  tft.fillScreen(bg); render(); dirty=false;
  brightness(true);
  NimBLEDevice::init("HairClip");
  NimBLEDevice::setMTU(247);
  auto* server=NimBLEDevice::createServer();
  server->advertiseOnDisconnect(true);
  auto* service=server->createService(serviceId);
  characteristic=service->createCharacteristic(valueId,NIMBLE_PROPERTY::READ|NIMBLE_PROPERTY::WRITE,sizeof readback);
  characteristic->setValue(reinterpret_cast<const uint8_t*>(readback), readLen);
  characteristic->setCallbacks(&callbacks);
  service->start();
  auto* adv=NimBLEDevice::getAdvertising();
  adv->addServiceUUID(serviceId); adv->enableScanResponse(true); adv->setName("HairClip"); adv->start();
}
void loop() {
  Message m;
  if(pop(m)) { apply(String(m.data,m.len)); commit(true); }
  uint32_t now=millis();
  if(leftButton.pressed(now)) { mode=mode>=7 ? 0 : mode+1; commit(true); }
  if(rightButton.pressed(now)) {
    on=!on;
    if(on) { tft.writecommand(0x11); waking=true; wakeAt=now; }
    else { brightness(false); tft.writecommand(0x10); waking=false; }
  }
  if(waking && now-wakeAt>=120) {
    waking=false; dirty=true; lastFrame=now;
    render(); dirty=false; brightness(true);
  }
  bool scrolling=on && !waking && lineWidth>w;
  if(on && !waking) {
    if(!dirty && scrolling && now-lastFrame>=33) {
      lastFrame=now; offset=(offset+2)%(lineWidth+w/2); dirty=true;
    }
    if(dirty) { render(); dirty=false; }
  }
  delay(scrolling?1:5);
}