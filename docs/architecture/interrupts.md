# Interrupt Architecture (GDT, IDT, PIC, PIT)

## Global Descriptor Table (`arch/x86/cpu/gdt.c`)

Flat 4 GiB segmentation model with 6 descriptors:

| Selector | Index | Description | DPL | Type |
| :--- | :--- | :--- | :--- | :--- |
| `0x00` | 0 | Null Descriptor | - | - |
| `0x08` | 1 | Kernel Code | 0 | Exec/Read |
| `0x10` | 2 | Kernel Data | 0 | Read/Write |
| `0x18` | 3 | User Code (Ring 3 prep) | 3 | Exec/Read |
| `0x20` | 4 | User Data (Ring 3 prep) | 3 | Read/Write |
| `0x28` | 5 | 32-bit TSS | 0 | Available TSS |

`gdt_flush` reloads `GDTR`, sets `DS/ES/FS/GS/SS` to `0x10`, and performs a far jump to `0x08`.

## Interrupt Descriptor Table (`arch/x86/interrupts/idt.c`)

256 32-bit interrupt gates:
- **Vectors 0–31**: CPU Exceptions (`isr0`..`isr31` in `isr.asm`).
- **Vectors 32–47**: Hardware IRQs (`irq0`..`irq15`) remapped from the 8259 PIC.
- **Vector `0x80`**: System call software interrupt (`isr_syscall`, DPL=3).

Unhandled CPU exceptions print the exception name, vector, error code, `EIP`, `CS`, `EFLAGS`, `ESP`, general-purpose registers, and `CR2` (for `#PF`), then invoke `kernel_panic()`.

## 8259 PIC (`arch/x86/interrupts/pic.c`)

- Master PIC (`0x20`/`0x21`) remapped to IDT vectors `0x20`–`0x27`.
- Slave PIC (`0xA0`/`0xA1`) remapped to IDT vectors `0x28`–`0x2F`.
- All IRQs are masked initially except cascade IRQ2; drivers explicitly unmask their IRQ via `pic_unmask_irq()`.
- `pic_send_eoi(irq)` sends `0x20` to Slave (if `irq >= 8`) and Master.

## Programmable Interval Timer (`drivers/timer/pit.c`)

- Base oscillator frequency: `1,193,182 Hz`.
- Configured in Mode 3 (square wave), Channel 0, default `100 Hz` (divisor `11931`, actual `100.0068 Hz`).
- Limitations: 16-bit divisor limits minimum frequency to `~18.2 Hz` (divisor 65535); integer division introduces slight frequency drift.
- Maintains a 64-bit `timer_ticks` counter accessed safely on 32-bit x86 with `cpu_irq_save()`/`cpu_irq_restore()`.
