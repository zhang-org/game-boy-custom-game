# RetroArch 1.15.0 (the version in Onion 4.3.1-1), without screen or sound, for the netplay test.
FROM debian:bookworm-slim
RUN apt-get update -qq && apt-get install -y -qq build-essential git ca-certificates pkg-config python3 iproute2 zlib1g-dev >/dev/null
RUN git clone -q --depth 1 -b v1.15.0 https://github.com/libretro/RetroArch.git /ra && cd /ra && \
    ./configure --disable-x11 --disable-wayland --disable-opengl --disable-opengles --disable-egl --disable-kms --disable-vulkan \
      --disable-sdl --disable-sdl2 --disable-alsa --disable-oss --disable-pulse --disable-jack --disable-ffmpeg --disable-qt \
      --disable-discord --disable-cheevos --disable-freetype --disable-udev --disable-materialui --disable-xmb --disable-ozone \
      --enable-networking --enable-networkgamepad >/tmp/configure.log 2>&1 && \
    make -j8 >/tmp/make.log 2>&1 || (tail -40 /tmp/configure.log /tmp/make.log; exit 1)
