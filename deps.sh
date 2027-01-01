#!/usr/bin/env bash
# Installs what is needed to build the game on Ubuntu and Debian. Run it as root.
#
# SDL3 is taken from the distribution if it has SDL3, SDL3_image and SDL3_ttf. Otherwise (e.g. Ubuntu 24.04) the
# three are downloaded from libsdl.org's releases, built and installed to PREFIX (/usr/local if not set).
set -euo pipefail

SDL=3.4.22
SDL_IMAGE=3.4.10
SDL_TTF=3.2.2
PREFIX=${PREFIX:-/usr/local}

apt-get install -y build-essential cmake curl pkg-config libboost-all-dev \
    libavformat-dev libswscale-dev libpng-dev libjpeg-dev libtiff-dev libwebp-dev

if apt-get install -y libsdl3-dev libsdl3-image-dev libsdl3-ttf-dev; then
    exit 0
fi

echo "This distribution has no SDL3 packages, building SDL3 from source"
# what SDL needs to open windows (X11 and Wayland), and what SDL_ttf needs for the fonts
apt-get install -y libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev \
    libxkbcommon-dev libwayland-dev wayland-protocols libdecor-0-dev libegl1-mesa-dev libgl1-mesa-dev libgles2-mesa-dev \
    libdbus-1-dev libibus-1.0-dev libudev-dev libasound2-dev libpulse-dev libfreetype-dev libharfbuzz-dev

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

build() {  # repository, name, version, further options for cmake
    local repository=$1 name=$2 version=$3
    shift 3
    curl -fsSL "https://github.com/libsdl-org/$repository/releases/download/release-$version/$name-$version.tar.gz" \
        | tar xz -C "$work"
    cmake -S "$work/$name-$version" -B "$work/$name" -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX="$PREFIX" -DCMAKE_PREFIX_PATH="$PREFIX" "$@"
    cmake --build "$work/$name" --parallel "$(nproc)"
    cmake --install "$work/$name"
}

build SDL SDL3 $SDL -DSDL_TESTS=OFF
build SDL_image SDL3_image $SDL_IMAGE -DSDLIMAGE_VENDORED=OFF -DSDLIMAGE_AVIF=OFF -DSDLIMAGE_JXL=OFF \
    -DSDLIMAGE_WEBP=ON -DSDLIMAGE_TIF=ON -DSDLIMAGE_SAMPLES=OFF -DSDLIMAGE_TESTS=OFF
build SDL_ttf SDL3_ttf $SDL_TTF -DSDLTTF_VENDORED=OFF -DSDLTTF_PLUTOSVG=OFF -DSDLTTF_SAMPLES=OFF
ldconfig
