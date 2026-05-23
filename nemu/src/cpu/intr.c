#include "cpu/exec.h"
#include "memory/mmu.h"

void raise_intr(uint8_t NO, vaddr_t ret_addr) {
  /* TODO: Trigger an interrupt/exception with ``NO''.
   * That is, use ``NO'' to index the IDT.
   */

  vaddr_t idt_entry = cpu.idtr.base + NO * 8;
  uint32_t desc_low = vaddr_read(idt_entry, 4);
  uint32_t desc_high = vaddr_read(idt_entry + 4, 4);

  Assert((desc_high >> 15) & 0x1, "IDT entry %u is not present", NO);

  t0 = cpu.eflags;
  rtl_push(&t0);
  t0 = cpu.cs;
  rtl_push(&t0);
  t0 = ret_addr;
  rtl_push(&t0);

  decoding.jmp_eip = (desc_low & 0xffff) | (desc_high & 0xffff0000);
  decoding.is_jmp = 1;
}

void dev_raise_intr() {
}
