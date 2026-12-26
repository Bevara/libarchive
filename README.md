# libarchive
This filter opens comic books in RAR archives and outputs a page, the first by default, as it is stored, for the decoder of its picture format (JPEG, PNG, WebP, GIF...). A .cbr file that is a ZIP or 7z archive goes on to comiczip or comic7z.

## What it does, and what it leaves to other filters

The filter lists the pictures of the archive in the order of their names -
numbers compared as numbers, so that `page9` comes before `page10`, hidden files
and `__MACOSX` left out - extracts one, and hands it over unchanged. It decodes no
picture: a page names the decoders its pictures need, or leaves `with` out and
the registry gives them.

```html
<img is="universal-img_1" src="book.cbr" using="mm_solver_minimal_1.0.9"
     with="libarchive_1;libjpeg_1;libpng_1;libwebp_1">
```

The format of a picture is read from its first bytes, not from its name: JPEG,
PNG, WebP, GIF, TIFF, JPEG 2000, BMP, AVIF, HEIF, JPEG XL, JPEG XR and QOI are
recognised. The first six were tried with their decoders.

There is one filter for each kind of archive:

| Files | Archive | Filter |
|---|---|---|
| `.cbz`, `.cbt` | ZIP, TAR | [comiczip](https://github.com/Bevara/comiczip) |
| `.cbr` | RAR | [libarchive](https://github.com/Bevara/libarchive) |
| `.cb7` | 7z | [comic7z](https://github.com/Bevara/comic7z) |

Archives often go by the name of another kind. The first bytes tell, and the file
then goes on, untouched, to the filter that reads it, if the page has it.

Two libraries read the archives, each where the other falls short:
[unarr](https://github.com/selmf/unarr) 1.2.1 reads RAR up to version 4, solid
archives included, but not RAR 5; [libarchive](https://libarchive.org/) 3.8.11 reads
RAR 5, but stops at the second file of a solid RAR 4 archive. No code comes from RAR
or UnRAR.

`unarr.patch` corrects unarr, which kept the repeated low bits of a distance
from one table of codes to the next.

## Limits

- Archives protected by a password are refused, and so are those in several
  volumes, self-extracting archives and ACE archives (.cba).
- A page that is cut short or fails its checksum is refused.
- The compression of RAR 2.x goes through unarr, but no such file was at hand
  to check it.

## Choosing a page

The number of pages goes to the page in the member `contents` of the JSON text set
as `Metadata` (`meta_json.h`): `contents()` of the universal tags returns it as a
list, and `item="3"` or `select(3)` chooses. Pages are counted from 1. It takes the
full solver 1.0.14 and the universal tags 1.0.13, or later ones.

## Verification

| Checked | Against | Result |
|---|---|---|
| the page extracted, 3 files from `test_signals/tools/gen_comic_samples.py` | the picture archived | identical, byte for byte |
| RAR 4 test archives of libarchive, one volume | unarr and libarchive | the 24 files both extract are identical |
| RAR 5 test archives of libarchive | their own checksums | read, except those that are damaged, encrypted or in several volumes |
| 480,000 damaged archives, natively, before 7z had its own filter, and 30,000 since | AddressSanitizer, UndefinedBehaviorSanitizer | no fault |

## Requirements

[CMake](https://cmake.org/) is used as a build system. To install it, follow
[Debian build instructions](developing_in_debian.md).

[Emscripten SDK](https://emscripten.org/) is required for building
WebAssembly artifacts. To install it, follow the
[Download and Install](https://emscripten.org/docs/getting_started/downloads.html)
guide:

```bash
cd $OPT

# Get the emsdk repo.
git clone https://github.com/emscripten-core/emsdk.git

# Enter that directory.
cd emsdk

# Download and install the latest SDK tools.
./emsdk install latest

# Make the "latest" SDK "active" for the current user. (writes ~/.emscripten file)
./emsdk activate latest
```

## Building the accessor

```bash
# Setup EMSDK and other environment variables. In practice EMSDK is set to be
# $OPT/emsdk.
source $OPT/emsdk/emsdk_env.sh

# Assuming you are in the root level of the cloned repo :
emcmake cmake .
emmake make
```

Once built, you can use and distribute libarchive_1.wasm with your universal tags.

## Documentation

For more details, please visit our documentation at https://bevara.com/documentation/develop/.
