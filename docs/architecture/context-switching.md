# x86 Context Switching (`arch/x86/cpu/context_switch.asm`)

## CPU Context Layout (`cpu_context_t`)

Defined in [include/arch/x86/context.h](file:///home/israfil/Desktop/cachyOS/include/arch/x86/context.h):

| Offset | Field | Purpose |
| :--- | :--- | :--- |
| `+0` | `esp` | Saved kernel stack pointer |
| `+4` | `ebp` | Saved base pointer |
| `+8` | `ebx` | Callee-saved register |
| `+12` | `esi` | Callee-saved register |
| `+16` | `edi` | Callee-saved register |
| `+20` | `eip` | Resume instruction pointer |
| `+24` | `eflags` | Saved CPU flags (including `IF`) |

## Calling Convention & Switch Mechanics

`void ctx_switch(cpu_context_t *old_ctx, const cpu_context_t *new_ctx)` follows the 32-bit cdecl ABI:
1. Saves `ebp`, `ebx`, `esi`, `edi`, return address (`eip`), caller `esp` (`esp + 4`), and `eflags` into `old_ctx` (unless `old_ctx == NULL`).
2. Loads `esp`, `ebp`, `ebx`, `esi`, `edi`, and `eflags` from `new_ctx`.
3. Jumps to `new_ctx->eip`.

## Three Execution Cases

1. **Initial Process Startup**: `pcb_init_context()` sets `esp = kernel_stack_top`, `eip = process_entry_trampoline`, `eflags = 0x202` (`IF=1`).
2. **Voluntary Yield (`process_yield()`)**: Interrupts are disabled via `cpu_irq_save()`, `ctx_switch` saves the yield return site, and restores `IF` upon return.
3. **Timer-Driven Preemption (PIT IRQ0)**: `pit_irq_handler()` acknowledges `pic_send_eoi(0)` **before** calling `scheduler_on_tick()`. When `ctx_switch` later resumes the preempted process, it returns through `scheduler_on_tick()` -> `pit_irq_handler()` -> `isr_dispatch()` -> `isr_common_stub` -> `iret`, cleanly restoring the interrupted frame.
