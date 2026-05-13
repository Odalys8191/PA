#include "cpu/exec.h"

static inline rtlreg_t logic_result(rtlreg_t val, int width) {
  return val & rtl_mask_width(width);
}

static inline void update_logic_flags(const rtlreg_t *result, int width) {
  rtl_set_CF(&tzero);
  rtl_set_OF(&tzero);
  rtl_update_ZFSF(result, width);
}

make_EHelper(test) {
  rtl_and(&t2, &id_dest->val, &id_src->val);
  t2 = logic_result(t2, id_dest->width);
  update_logic_flags(&t2, id_dest->width); 
  print_asm_template2(test);
}

make_EHelper(and) {
  rtl_and(&t2, &id_dest->val, &id_src->val);
  operand_write(id_dest, &t2);
  t2 = logic_result(t2, id_dest->width);
  update_logic_flags(&t2, id_dest->width);

  print_asm_template2(and);
}

make_EHelper(xor) {
  rtl_xor(&t2, &id_dest->val, &id_src->val);
  operand_write(id_dest, &t2);

  rtl_set_CF(&tzero);
  rtl_set_OF(&tzero);
  rtl_update_ZFSF(&t2, id_dest->width);
  print_asm_template2(xor);
}

make_EHelper(or) {
  rtl_or(&t2, &id_dest->val, &id_src->val);
  operand_write(id_dest, &t2);
  t2 = logic_result(t2, id_dest->width);
  update_logic_flags(&t2, id_dest->width);
  
  print_asm_template2(or);
}

make_EHelper(sar) {
  rtlreg_t count = id_src->val & 0x1f;
  if (count != 0) {
    rtlreg_t val = id_dest->val & rtl_mask_width(id_dest->width);
    rtl_sext(&t2, &val, id_dest->width);
    rtl_sar(&t2, &t2, &count);
    operand_write(id_dest, &t2);
    t2 = logic_result(t2, id_dest->width);
    rtl_update_ZFSF(&t2, id_dest->width);
  }
 // unnecessary to update CF and OF in NEMU 
  print_asm_template2(sar);
}

make_EHelper(shl) {
  rtlreg_t count = id_src->val & 0x1f;
  if (count != 0) {
    rtlreg_t val = id_dest->val & rtl_mask_width(id_dest->width);
    rtl_shl(&t2, &val, &count);
    operand_write(id_dest, &t2);
    t2 = logic_result(t2, id_dest->width);
    rtl_update_ZFSF(&t2, id_dest->width);
  }
  // unnecessary to update CF and OF in NEMU

  print_asm_template2(shl);
}

make_EHelper(shr) {
  rtlreg_t count = id_src->val & 0x1f;
  if (count != 0) {
    rtlreg_t val = id_dest->val & rtl_mask_width(id_dest->width);
    rtl_shr(&t2, &val, &count);
    operand_write(id_dest, &t2);
    t2 = logic_result(t2, id_dest->width);
    rtl_update_ZFSF(&t2, id_dest->width);
  }
  // unnecessary to update CF and OF in NEMU

  print_asm_template2(shr);
}

make_EHelper(setcc) {
  uint8_t subcode = decoding.opcode & 0xf;
  rtl_setcc(&t2, subcode);
  operand_write(id_dest, &t2);

  print_asm("set%s %s", get_cc_name(subcode), id_dest->str);
}

make_EHelper(not) {
  rtl_mv(&t2, &id_dest->val);
  rtl_not(&t2);
  operand_write(id_dest, &t2);

  print_asm_template1(not);
}
