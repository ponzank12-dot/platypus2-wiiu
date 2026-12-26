name: Build Platypus 2 Wii U (.wuhb)

on:
  push:
    branches: [ main, master ]
  workflow_dispatch:

jobs:
  build-wiiu:
    runs-on: ubuntu-latest
    container:
      image: devkitpro/devkitppc:latest

    steps:
      - name: Checkout repository
        uses: actions/checkout@v4

      - name: Install Wii U SDL2 libraries
        run: |
          sed -i '/\[options\]/a XferCommand = /usr/bin/curl -A "pacman" -L -C - -f -o %o %u' /opt/devkitpro/pacman/etc/pacman.conf
          dkp-pacman -Sy --noconfirm wiiu-sdl2 wiiu-sdl2_image wiiu-sdl2_mixer

      - name: Compile Platypus2.wuhb
        run: make

      - name: Upload Platypus2.wuhb artifact
        uses: actions/upload-artifact@v4
        with:
          name: Platypus2-WiiU
          path: Platypus2.wuhb
