# FreeType 2.13.3

Reads the fonts for RmlUi (see `deps/RmlUi`) in the Windows build: <https://freetype.org>. It is distributed under the
FreeType License ([FTL.TXT](FTL.TXT), see [LICENSE.TXT](LICENSE.TXT)).

Static library for 64-bit MinGW, built from the source of the release without the optional libraries:

    cmake -DCMAKE_BUILD_TYPE=Release -DFT_DISABLE_ZLIB=ON -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_PNG=ON \
          -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON
