# HairClip 

a hair clip with a tiny screen that i can change from my phone 

it's a LilyGO T-Display (ESP32 with a 1.14" screen) running on a small LiPo battery. i send it text over bluetooth and it shows up on the clip right away, in cursive, with colors and little pixel emojis.

## controlling it

easiest way is the web page: **https://noorkgill.github.io/HairClip/**

on iPhone open it in **Bluefy** (Safari can't do bluetooth). on Android or a computer, Chrome works. hit connect, pick HairClip, type, send.

you can also use **nRF Connect**: connect to HairClip, open the custom service, tap the write arrow, switch the format to Text (UTF-8), and send.

## what you can send

start a message with a style name if you want to change the look:

```
pinkfont i love you <3
yellowfont miss u
dark hello *star*
blue
```

just sending a style name changes the color and keeps the text.

styles: `dark` (default), `pink`, `blue`, `green`, `purple`, `yellow`, `orange`, `white`, `pinkfont`, `yellowfont`

short text stays centered, long text scrolls. whatever's on the clip gets saved, so it's still there after turning it off.

## emojis

real emojis from the keyboard work for the ones i drew. if your app won't let you type emojis, use these:

`<3` 🖤 · `:heart eyes:` 😻 · `:pray:` 🙏 · `:celebrate:` 🎉 · `:heartface:` 🥰 · `*fir*` 🔥 · `b)` 😎 · `*pout*` 🥺 · `*star*` ⭐ · `:bot:` 🤖 · `*bigeyes*` 🫪 · `:tired:` 🥱 · `:drained:` 🫩 · `:happycat:` 😺 · `:hearthand:` 🫶

## buttons

- left button: next color
- right button: screen on/off (bluetooth stays on so you can still change it)

## what i used

- LilyGO T-Display (original ESP32 version, not the S3)
- 3.7V LiPo with a JST 1.25mm plug (check the red wire lines up with + before plugging in, some are backwards)
- a flat-top hair clip, mounting tape and glue

the font is Italianno (free, SIL Open Font License). if the font file is missing it falls back to the pixel font.

## other notes

built with PlatformIO, TFT_eSPI and NimBLE. made with help from Schematik.

- service: `443f8200-5594-4ccd-9965-99b9aa52e411`
- characteristic (read/write): `443f8201-5594-4ccd-9965-99b9aa52e411`
- messages up to 200 bytes
