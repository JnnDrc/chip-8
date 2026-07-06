#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdbool.h>

#include <raylib.h>

#define BEEP_WAV_DATA
#include "beep_wav.h"

#define LOG TraceLog
#define FMTBOOL(b) b ? "true" : "false"

enum flags {F_NONE = 0, F_DEBUG = 1};
#define FLAG(flags,flag) (flags & flag)

#define INSTS_PER_SEC 600

uint8_t font[] = {
    // 5 bytes
    0xF0, 0x90, 0x90, 0x90, 0xF0, // 0  : 0x0
    0x20, 0x60, 0x20, 0x20, 0x70, // 1  : 0x5
    0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2  ...
    0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
    0x90, 0x90, 0xF0, 0x10, 0x10, // 4
    0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
    0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
    0xF0, 0x10, 0x20, 0x40, 0x40, // 7
    0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
    0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
    0xF0, 0x90, 0xF0, 0x90, 0x90, // A
    0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
    0xF0, 0x80, 0x80, 0x80, 0xF0, // C
    0xE0, 0x90, 0x90, 0x90, 0xE0, // D
    0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
    0xF0, 0x80, 0xF0, 0x80, 0x80  // F : 0x80
};

#ifdef RAYLIB_H
#define CH8_KEY_1 KEY_ONE      // 1 -> 1
#define CH8_KEY_2 KEY_TWO      // 2 -> 2
#define CH8_KEY_3 KEY_THREE    // 3 -> 3
#define CH8_KEY_C KEY_FOUR     // C -> 4
#define CH8_KEY_4 KEY_Q        // 4 -> Q
#define CH8_KEY_5 KEY_W        // 5 -> W
#define CH8_KEY_6 KEY_E        // 6 -> E
#define CH8_KEY_D KEY_R        // D -> R
#define CH8_KEY_7 KEY_A        // 7 -> A
#define CH8_KEY_8 KEY_S        // 8 -> S
#define CH8_KEY_9 KEY_D        // 9 -> D
#define CH8_KEY_E KEY_F        // E -> F
#define CH8_KEY_A KEY_Z        // A -> Z
#define CH8_KEY_0 KEY_X        // 0 -> X
#define CH8_KEY_B KEY_C        // B -> C
#define CH8_KEY_F KEY_V        // F -> V
#endif /* RAYLIB_H */

typedef struct chip8{
    // memory
    uint8_t mem[0x1000];
    #define PROGRAM_INIT 0x200

    // registers
    uint8_t V[0x10];
    uint16_t I;
    uint8_t DT, ST;
    uint16_t PC;
    uint16_t stack[0x10];
    int8_t SP;
    // display
    #define W 64
    #define H 32
    #define SCALE 12
    int8_t framebuffer[W*H];
    // keypad
    uint8_t keypad[0x10];

    uint8_t state;
    #define HALT 0
    #define RUNNING 1
    size_t cycles;

    Sound beep;
    bool is_beeping;
}chip8_t;

// ----------------------------

void chip8_init(chip8_t* c8, char* rom);

void chip8_exec(chip8_t* c8);
void chip8_timr(chip8_t* c8);

void chip8_keys(chip8_t* c8);
void chip8_draw(chip8_t* c8);

//----------------------------

void debug_print(chip8_t *c8);

uint8_t flags = 0;
Color bg = BLACK;
Color fg = WHITE;
bool clipping = true;
bool i_mem    = false;
bool vnjump    = false;

int main(int argc, char** argv){

#ifdef DEBUG
    SetTraceLogLevel(LOG_DEBUG);
#endif
    bool debug_run = false;
    int insts_per_sec = INSTS_PER_SEC;

    if(argc < 2){
        LOG(LOG_ERROR,"C8: ROM not provided");
        return EXIT_FAILURE;
    }
    for(int i = 2; i < argc; i++){
        if(!strcmp(argv[i],"--dbg")) flags ^= F_DEBUG;
        else if(!strcmp(argv[i],"--fg")) fg = GetColor(strtoul(argv[++i],NULL,16));
        else if(!strcmp(argv[i],"--bg")) bg = GetColor(strtoul(argv[++i],NULL,16));
    }

    FILE* fp = fopen(".ch8.conf","r");
    if(fp){
        LOG(LOG_INFO,"C8: Loading custom colors from file");
        char line[128];
        while(fgets(line,sizeof(line),fp)){
            char k[16];
            char v[32];
            sscanf(line, " %15[^=]=%31s", k, v);
            printf("%s=%s\n",k,v);
            if(!strcmp(k,"fg"))          fg = GetColor((strtoul(v,NULL,16) << 8) | 0x000000ff);
            else if(!strcmp(k,"bg"))     bg = GetColor((strtoul(v,NULL,16) << 8) | 0x000000ff);
            else if(!strcmp(k,"ips"))    insts_per_sec = strtoul(v,NULL,10);
            else if(!strcmp(k,"imem"))   i_mem = strcmp(k,"true") ? true : false;
            else if(!strcmp(k,"noclip")) clipping = strcmp(k,"true") ? true : false;
            else if(!strcmp(k,"vnjmp"))  vnjump = strcmp(k,"true") ? true : false;
        }
        printf("fg = %hhu %hhu %hhu %hhu\n",fg.r,fg.g,fg.b,fg.a);
        printf("bg = %hhu %hhu %hhu %hhu\n",bg.r,bg.g,bg.b,bg.a);
        fclose(fp);
    }

    // initialization
    InitAudioDevice();

    chip8_t ch8 = {0}; // create and initialize chip-8 instance
    chip8_init(&ch8,argv[1]);

    InitWindow(W * SCALE,H * SCALE,"CHIP-8");
    
    SetTargetFPS(insts_per_sec);

    if(FLAG(flags,F_DEBUG)) puts("\033[2J");

    double time = 0.0;
    double prev_time = GetTime();
    
    // main loop
    while (ch8.state){
        double current_time = GetTime();
        double delta = current_time - prev_time;
        prev_time = current_time;
        time += delta;

        if(WindowShouldClose()) ch8.state = HALT;
        if(IsKeyPressed(KEY_G)){
            flags ^= F_DEBUG;
            puts("\033[2J");
        }

        // update
        if(FLAG(flags,F_DEBUG)){
            debug_print(&ch8);
            if(IsKeyPressed(KEY_M)) debug_run = !debug_run;
            if(IsKeyPressed(KEY_N) || debug_run){
            if(time >= 1/60.0) { 
                    chip8_timr(&ch8);
                    time -= 1/60.0;
                }
                chip8_keys(&ch8);
                chip8_exec(&ch8);
            }
        }else{
            if(time >= 1/60.0) { 
                    chip8_timr(&ch8);
                    time -= 1/60.0;
                }
            chip8_keys(&ch8);
            chip8_exec(&ch8);
        }
        // draw
        chip8_draw(&ch8);
    }
    
    UnloadSound(ch8.beep);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}

void debug_print(chip8_t *c8){
        printf("\033[0;0H");
        puts("chip8-debuger ---------------------------------\n");
        printf("Cycle: %zu, current instruction %04hx at %04hx\n",c8->cycles,(c8->mem[c8->PC] << 8) | c8->mem[c8->PC+1],c8->PC);
        printf("Registers: I: %hx SP: %hd DT: %hhu ST: %hhu\n",c8->I,c8->SP,c8->DT,c8->ST);
        printf("V0: %hhu V1: %hhu V2: %hhu V3: %hhu V4: %hhu V5: %hhu V6: %hhu V7: %hhu\n",c8->V[0x0],c8->V[0x1],c8->V[0x2],c8->V[0x3],c8->V[0x4],c8->V[0x5],c8->V[0x6],c8->V[0x7]);
        printf("V8: %hhu V9: %hhu VA: %hhu VB: %hhu VC: %hhu VD: %hhu VE: %hhu VF: %hhu\n",c8->V[0x8],c8->V[0x9],c8->V[0xA],c8->V[0xB],c8->V[0xC],c8->V[0xD],c8->V[0xE],c8->V[0xF]);
        printf("Keypad: (%d) (%d) (%d) (%d)\n",c8->keypad[1],c8->keypad[2],c8->keypad[3],c8->keypad[0xC]);
        printf("        (%d) (%d) (%d) (%d)\n",c8->keypad[4],c8->keypad[5],c8->keypad[6],c8->keypad[0xD]);
        printf("        (%d) (%d) (%d) (%d)\n",c8->keypad[7],c8->keypad[8],c8->keypad[9],c8->keypad[0xE]);
        printf("        (%d) (%d) (%d) (%d)\n",c8->keypad[0xA],c8->keypad[0],c8->keypad[0xB],c8->keypad[0xF]);
}

void chip8_init(chip8_t* c8, char* rom){
    // rom

    // open rom
    FILE* romf = fopen(rom,"rb");
    if(!romf){
        LOG(LOG_FATAL,"C8: ROM is invalid or doesn't exist");
    }

    // get and assure rom size
    fseek(romf,0,SEEK_END);
    size_t romf_size = ftell(romf);
    if(romf_size > sizeof(c8->mem) - PROGRAM_INIT){
        LOG(LOG_FATAL,"C8: ROM is too big");
    }
    rewind(romf);

    // copy rom data to memory
    if(fread(&c8->mem[PROGRAM_INIT],1,romf_size,romf) != romf_size){
        LOG(LOG_FATAL,"C8: Failed to read ROM");
    }
    fclose(romf);
    LOG(LOG_INFO,"C8: Rom %s loaded into memory",rom);    

    // copy font to memory
    memcpy(c8->mem,font,sizeof(font));
    

    c8->PC = PROGRAM_INIT;  // set entry_point
    c8->SP = -1;            // set stack pointer to -1 (bottom)
    c8->state = RUNNING;    // set chip8 to running
    
    Wave beep = LoadWaveFromMemory(".wav",beep_wav,BEEP_WAV_SIZE);
    c8->beep = LoadSoundFromWave(beep);
    UnloadWave(beep);
    c8->is_beeping = false;


    // Memory log for debug
#ifdef DEBUG
    FILE* m = fopen(".memlog","wb");
    for(size_t i = 0; i < sizeof(c8->mem); i+=2){
        if (i % 16 == 0){
            fprintf(m,"\n%04zx: ",i);
        }
        fprintf(m,"%02x%02x ",c8->mem[i],c8->mem[i+1]);
    }
    fclose(m);
#endif
}

void chip8_exec(chip8_t* c8){
    if(!FLAG(flags,F_DEBUG))
        LOG(LOG_DEBUG,"C8: Executing cycle %zu",c8->cycles);

    if(c8->PC > sizeof c8->mem){
        LOG(LOG_FATAL,"C8: PC out of bounds, PC: %x, MEM: %x",c8->PC,sizeof c8->mem);
    }
    uint16_t inst = (c8->mem[c8->PC] << 8) | c8->mem[c8->PC+1];

    if(!FLAG(flags,F_DEBUG))
        LOG(LOG_DEBUG,"C8: Instruction %04hx at address %04hx",inst,c8->PC);

    static bool pressed;
    static bool released;
    static uint8_t key;
// macros to get the operands
#define X(i)    ((i & 0x0F00)>>8)
#define Y(i)    ((i & 0x00F0)>>4)
#define N(i)    ((i & 0x000F))
#define NN(i)   ((i & 0x00FF))
#define NNN(i)  ((i & 0x0FFF))
    switch (inst & 0xF000){
        case 0x0:
            switch(inst & 0x00FF){
                case 0xE0:
                    for (int i = 0; i < W*H; i++) c8->framebuffer[i] = 0;
                    c8->PC+=2;
                    break;
                case 0xEE:
                    c8->PC = c8->stack[c8->SP]+2;
                    c8->SP--;
                    break;
                default:
                    LOG(LOG_FATAL,"C8: invalid instruction %x at %x",inst,c8->PC);
                    break;
            }
            break;
        case 0x1000:
            c8->PC = NNN(inst);
            break;
        case 0x2000:
            c8->stack[(++c8->SP)] = c8->PC;
            c8->PC = NNN(inst);
            break;
        case 0x3000:
            if(c8->V[X(inst)] == NN(inst)) c8->PC+=2;
            c8->PC+=2;
            break;
        case 0x4000:
            if(c8->V[X(inst)] != NN(inst)) c8->PC+=2;
            c8->PC+=2;
            break;
        case 0x5000:
            if(c8->V[X(inst)] == c8->V[(Y(inst))]) c8->PC+=2;
            c8->PC+=2;
            break;
        case 0x6000:
            c8->V[X(inst)] = NN(inst);
            c8->PC+=2;
            break;
        case 0x7000:
            c8->V[X(inst)] += NN(inst);
            c8->PC+=2;
            break;
        case 0x8000:
            uint8_t vx = c8->V[X(inst)];
            uint8_t vy = c8->V[Y(inst)];
            switch(inst & 0x000F){
                case 0x0:
                    c8->V[X(inst)] = vy;
                    c8->PC+=2;
                    break;
                case 0x1:
                    c8->V[X(inst)] |= vy;
                    c8->V[0xF] = 0;
                    c8->PC+=2;
                    break;
                case 0x2:
                    c8->V[X(inst)] &= vy;
                    c8->V[0xF] = 0;
                    c8->PC+=2;
                    break;
                case 0x3:
                    c8->V[X(inst)] ^= vy;
                    c8->V[0xF] = 0;
                    c8->PC+=2;
                    break;
                case 0x4:
                    c8->V[X(inst)] = vx + vy;
                    c8->V[0xF] = (vx > (0xFF - vy)) ? 1 : 0;
                    c8->PC += 2;
                    break;
                case 0x5:
                    c8->V[X(inst)] = vx - vy;
                    c8->V[0xF] = (vx >= vy) ? 1 : 0;
                    c8->PC += 2;
                    break;
                case 0x6:
                    c8->V[X(inst)] = vy >> 1;
                    c8->V[0xF] = (vx & 0x1);
                    c8->PC += 2;
                    break;
                case 0x7:
                    c8->V[X(inst)] = vy - vx;
                    c8->V[0xF] = (vy >= vx) ? 1 : 0;
                    c8->PC += 2;
                    break;
                case 0xE:
                    c8->V[X(inst)] = vy << 1;
                    c8->V[0xF] = ((vx >> 7) & 0x1);
                    c8->PC += 2;
                    break;
            }
            break;
        case 0x9000:
            if(c8->V[X(inst)] != c8->V[Y(inst)]) c8->PC+=2;
            c8->PC+=2;
            break;
        case 0xA000:
            c8->I = NNN(inst);
            c8->PC+=2;
            break;
        case 0xB000:
            if(vnjump) c8->PC = NNN(inst) + c8->V[X(inst)];
            else       c8->PC = NNN(inst) + c8->V[0];
            break;
        case 0xC000:
            c8->V[X(inst)] = (rand() % 256) & NN(inst);
            c8->PC+=2;
            break;
        case 0xD000:{
                uint8_t vx = c8->V[X(inst)], vy = c8->V[Y(inst)], n = N(inst);
                int x = vx % W;
                int y = vy % H;
                c8->V[0xF] = 0;
                
                for(int dy = 0; dy < n; dy++){
                    if(clipping && ((y + dy) >= H)) break;
                    int py = y + dy;
                    int pixel = c8->mem[c8->I+dy];
                    for(int dx = 0; dx < 8; dx++){
                        if(pixel & (0x80 >> dx)){
                            if(clipping && ((x + dx) >= W)) break;
                            int px = x + dx;

                            int i = px + (py*W);
                            if(c8->framebuffer[i]) c8->V[0xF] = 1;
                            c8->framebuffer[i] ^= 1;
                        }
                    }
                }

                c8->PC+=2;
                break;
            }
        case 0xE000:
            switch(inst & 0x00FF){
                case 0x9E:
                    if(c8->keypad[c8->V[X(inst)]]){
                        c8->PC+=2;
                    }
                    c8->PC+=2;
                    break;
                case 0xA1:
                    if(!c8->keypad[c8->V[X(inst)]]){
                        c8->PC+=2;
                    }
                    c8->PC+=2;
                    break;
                default:
                    LOG(LOG_FATAL,"C8: invalid instruction %x at %x",inst,c8->PC);
                    break;
            }
            break;
        case 0xF000:
            switch(inst & 0x00FF){
                case 0x07:
                    c8->V[X(inst)] = c8->DT;
                    c8->PC+=2;
                    break;
                case 0x0A:{
                              // BUG: NOT RELEASED
                    if(!pressed && !released){
                        for(uint8_t i = 0; i < 0x10; i++){
                            if(c8->keypad[i]){
                                key = i;
                                pressed = true;
                                break;
                            }
                        }
                    }
                    if(pressed && !released){
                        if(!c8->keypad[key]) released = true;
                    }
                    if(pressed && released){
                        c8->V[X(inst)] = key;
                        c8->PC+=2;
                        pressed = false;
                        released = false;
                        key = -1;
                    }
                    printf("pressed: %s, released: %s\n", FMTBOOL(pressed), FMTBOOL(released));
                    break;
                }
                case 0x15:
                    c8->DT = c8->V[X(inst)];
                    c8->PC+=2;
                    break;
                case 0x18:
                    c8->ST = c8->V[X(inst)];
                    c8->PC+=2;
                    break;
                case 0x1E:
                    c8->I += c8->V[X(inst)];
                    c8->PC+=2;
                    break;
                case 0x29:
                    c8->I = c8->V[X(inst)] * 5;
                    c8->PC+=2;
                    break;
                case 0x33:
                    c8->mem[c8->I] = c8->V[X(inst)] / 100;
                    c8->mem[c8->I+1] = (c8->V[X(inst)] / 10) % 10;
                    c8->mem[c8->I+2] = c8->V[X(inst)] % 10;
                    c8->PC+=2;
                    break;
                case 0x55:{
                    uint16_t _I = c8->I;
                    uint16_t* I = i_mem ? &_I : &c8->I;
                    for (int i = 0; i <= X(inst); i++) {
                      c8->mem[(*I)++] = c8->V[i];
                    }
                    c8->PC+=2;
                    break;
                }
                case 0x65:{
                    uint16_t _I = c8->I;
                    uint16_t* I = i_mem ? &_I : &c8->I;
                    for (int i = 0; i <= X(inst); i++) {
                      c8->V[i] = c8->mem[(*I)++];
                    }
                    c8->PC+=2;
                    break;
                }
            }
            break;
        default:
            getc(stdin);
            LOG(LOG_FATAL,"C8: invalid instruction %x at %x",inst,c8->PC);
            break;
    }

    c8->cycles++;
}

void chip8_timr(chip8_t* c8){
    if (c8->DT > 0) c8->DT--;

    if (c8->ST > 0){
        c8->ST--;
        if(!c8->is_beeping){
            PlaySound(c8->beep);
            c8->is_beeping = true;
        }
    }else if(c8->is_beeping){
        StopSound(c8->beep);
        c8->is_beeping = false;
    }
}

void chip8_keys(chip8_t* c8){
    c8->keypad[0]   = IsKeyDown(CH8_KEY_0);
    c8->keypad[1]   = IsKeyDown(CH8_KEY_1);
    c8->keypad[2]   = IsKeyDown(CH8_KEY_2);
    c8->keypad[3]   = IsKeyDown(CH8_KEY_3);
    c8->keypad[4]   = IsKeyDown(CH8_KEY_4);
    c8->keypad[5]   = IsKeyDown(CH8_KEY_5);
    c8->keypad[6]   = IsKeyDown(CH8_KEY_6);
    c8->keypad[7]   = IsKeyDown(CH8_KEY_7);
    c8->keypad[8]   = IsKeyDown(CH8_KEY_8);
    c8->keypad[9]   = IsKeyDown(CH8_KEY_9);
    c8->keypad[0xA] = IsKeyDown(CH8_KEY_A);
    c8->keypad[0xB] = IsKeyDown(CH8_KEY_B);
    c8->keypad[0xC] = IsKeyDown(CH8_KEY_C);
    c8->keypad[0xD] = IsKeyDown(CH8_KEY_D);
    c8->keypad[0xE] = IsKeyDown(CH8_KEY_E);
    c8->keypad[0xF] = IsKeyDown(CH8_KEY_F);
}

void chip8_draw(chip8_t* c8){
    BeginDrawing();

    ClearBackground(bg);

    for (int x = 0; x < W; x++) {
        for (int y = 0; y < H; y++) {
            if (c8->framebuffer[x + (y * W)]){
                DrawRectangle(x*SCALE,y*SCALE,SCALE,SCALE,fg);
            }
        }
    }

    EndDrawing();
}
