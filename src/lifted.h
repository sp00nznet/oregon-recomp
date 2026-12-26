/*
 * lifted.h - what the generated C (work/<game>/gen/) compiles against.
 *
 * The CPU model is pcrecomp's runtime/recomp16/cpu.h, used as-is. Everything
 * the lifted code calls out to -- interrupts, ports, indirect dispatch --
 * is declared here and implemented by the DOS machine in src/.
 * See docs/STATUS.md.
 */
#pragma once

#define RECOMP_MEM_HOOK          /* planar VGA: A000 is not plain memory */
#define RECOMP_IRQ               /* loops poll the timer/keyboard/SB */
#include "recomp16/cpu.h"
#include "recomp16/codeblob.h"

/* ---- services ---- */
void dos_int21(CPU *cpu);
void bios_int10(CPU *cpu);
void bios_int16(CPU *cpu);
void int_handler(CPU *cpu, unsigned num);
void irq_window(CPU *cpu);                 /* sti */
void guest_clock(void);                    /* the game reads its clock */
void host_text(CPU *cpu);                  /* the game draws a string (HOOKS in tools/lift.py) */

void glyph_before(CPU *cpu);               /* and one letter of it (sharp.c) */
void glyph_after(CPU *cpu);
void strip_before(CPU *cpu);               /* a picture copied to the screen (smooth.c) */
void strip_after(CPU *cpu);

uint8_t  port_in8(CPU *cpu, uint16_t port);
uint16_t port_in16(CPU *cpu, uint16_t port);
void     port_out8(CPU *cpu, uint16_t port, uint8_t v);
void     port_out16(CPU *cpu, uint16_t port, uint16_t v);

/* ---- indirect control flow ---- */
void recomp_div0(const char *what);
void recomp_dispatch(CPU *cpu, uint16_t seg, uint16_t off);   /* jmp: no frame */
void dispatch_near(CPU *cpu, uint16_t cs, uint16_t off);      /* call: 2-byte frame pushed */
void dispatch_far(CPU *cpu, uint16_t seg, uint16_t off);      /* call: 4-byte frame pushed */
int  cpu_lar(CPU *cpu, uint16_t sel, uint16_t *out);
int  cpu_lsl(CPU *cpu, uint16_t sel, uint16_t *out);

typedef struct { uint32_t addr; void (*fn)(CPU *); } RecompFunc;

/* One lifted program, emitted by tools/lift.py into work/<id>/gen/recomp_dispatch.c.
 * It loads at LOAD_SEG (in tools/lift.py too, baked into the lifted C). */
#define PSP_SEG  0x0100
#define LOAD_SEG 0x0110
typedef struct {
    const char *id, *exe;
    uint16_t entry_cs, entry_ip, entry_ss, entry_sp, dgroup;
    const RecompFunc *funcs; unsigned nfuncs;
    const uint8_t *image; unsigned image_len;
    const uint16_t (*relocs)[2]; unsigned nrelocs;
    const CodeBlobEntry *blobs; unsigned nblobs;      /* the sound drivers it loads (codeblob.h) */
    uint16_t *blob_seg; const uint32_t *blob_virt; unsigned blob_slots;
} Program;
