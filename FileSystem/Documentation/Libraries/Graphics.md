# Fonts and pictures for applications from others

FreeType, HarfBuzz and the picture libraries are the usual ones, with their own headers and their own documentation: nothing was added to
their interfaces. They are for applications with [Newlib](Newlib.md), and each one only contains what it uses of them. For TightOS applications
without it, there are [Imaging](Imaging.md) and [Fonts](Fonts.md).

| Library | Version | What it does | In `Build.bat` | Header | Documentation |
|---|---|---|---|---|---|
| FreeType | 2.15.0 | Draws the letters of font files, also WOFF and WOFF2 | `FreeType Png Zlib Brotli Newlib` | `<ft2build.h>`, then `FT_FREETYPE_H` | [freetype.org](https://freetype.org/freetype2/docs/) |
| HarfBuzz | 15.2.0 | Which letters of a font a text becomes, and where they go | `HarfBuzz FreeType Png Zlib Brotli LibStdCxx Newlib` | `<hb.h>`, `<hb-ft.h>` | [harfbuzz.github.io](https://harfbuzz.github.io/) |
| Png | libpng 1.6.59 | PNG pictures | `Png Zlib Newlib` | `<png.h>` | [libpng.org](http://libpng.org/pub/png/libpng-manual.txt) |
| Jpeg | libjpeg-turbo 3.2.2 | JPEG pictures, with the interface of libjpeg 6b | `Jpeg Newlib` | `<stdio.h>`, then `<jpeglib.h>` | [libjpeg-turbo.org](https://libjpeg-turbo.org/) |
| Webp | libwebp 1.6.0 | WebP pictures, also moving ones | `Webp Newlib` | `<webp/decode.h>`, `<webp/encode.h>` | [developers.google.com](https://developers.google.com/speed/webp/docs/api) |

The fonts of TightOS are files in `System\\Fonts` of the disk that it started from, see `getbootdisk_np()` in [Newlib](Newlib.md#unistd_nph).

## Skia

The 2D graphics of WebKit is in the repository `TightOS-Browser`, `Source\\Common\\Skia`. It draws on the processor: TightOS has no OpenGL. An
application that uses it has these lines:

```bat
CALL "%~dp0..\\..\\Common\\BuildApplication.bat" "%~dp0" MyApp Skia HarfBuzz FreeType Webp Jpeg Png Zlib Brotli LibStdCxx Newlib %*
```

```text
# In Application.txt: Skia is built without RTTI.
cpp-option -fno-rtti
cpp-option -std=c++23
```

Its headers are like `include/core/SkCanvas.h`. Fonts come from a directory with `SkFontMgr_New_Custom_Directory()`. It draws into any block of
pixels, also that of an [`Image`](Imaging.md), with `SkSurfaces::WrapPixels()` and `kBGRA_8888_SkColorType`. Left out: the SVG pictures in fonts.

`graphicstest` checks all of these libraries, and `graphicsdemo` shows what they draw. Both are test applications, in no setup. An application with forms can not print to the console that
started it, so they are two: see `Source\\Apps` of `TightOS-Browser`.
