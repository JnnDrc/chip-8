# CHIP-8

just a chip-8 emulator

## Compile

in terminal
1. git clone https://github.com/JnnDrc/chip8-emu
2. cd chip8-emu
3. make
if you dont have make(you should, it's good), use this command:
    > gcc -o chip8 chip8.c -Wall -Wextra -O3 -I./ext -L./ext -lraylib (if in windows -lwinmm -lopengl32 -lgdi32) (if in linux -lopengl32 -lX11)

### Raylib

it uses Raylib to draw on the screen, if you don't know it, go now
[http://github.com/raysan5/raylib]

## Roms
some roms are avaible in the roms directory

- test: test suit mabe by Timendus, [https://github.com/Timendus/chip8-test-suite]

## Colors

you can change background and foreground colors (by default black and white) creating
ch8.conf file on the same directory of the executable and writing on it:
```conf
fg=rrggbb
bg=rrggbb
```
the red, green and blue components are in hexadecimal
the alpha channel is ommited and set to 255 (WARN: including an aplha channel at the end will erase the red channel)
