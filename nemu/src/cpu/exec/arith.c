#include "cpu/exec.h"

static inline rtlreg_t mask_width(int width) {
  return rtl_mask_width(width);
}

static inline rtlreg_t sign_bit(int width) {
  return 1u << (width * 8 - 1);
}

static inline void set_CF(bool val) {
  rtl_li(&t0, val);
  rtl_set_CF(&t0);
}

static inline void set_OF(bool val) {
  rtl_li(&t0, val);
  rtl_set_OF(&t0);
}

static inline void update_add_flags(rtlreg_t dest, rtlreg_t src, rtlreg_t result, int width) {
  rtlreg_t mask = mask_width(width);
  rtlreg_t sign = sign_bit(width);
  rtlreg_t d = dest & mask;
  rtlreg_t s = src & mask;
  rtlreg_t r = result & mask;
  
  set_CF(r < d);
  set_OF((~(d ^ s) & (d ^ r) & sign) != 0);
  rtl_update_ZFSF(&r, width);
}

static inline void update_sub_flags(rtlreg_t dest, rtlreg_t src, rtlreg_t result, int width) {
  rtlreg_t mask = mask_width(width);
  rtlreg_t sign = sign_bit(width);
  rtlreg_t d = dest & mask;
  rtlreg_t s = src & mask;
  rtlreg_t r = result & mask;

  set_CF(d < s);
  set_OF(((d ^ s) & (d ^ r) & sign) != 0);
  rtl_update_ZFSF(&r, width);
}

static inline bool mul_overflow(rtlreg_t hi, rtlreg_t lo, int width) {
  if (width == 4) {
    return hi != 0;
  }
  return ((lo >> (width * 8)) & mask_width(width)) != 0;
}

static inline bool imul_overflow(rtlreg_t hi, rtlreg_t lo, int width) {
  rtlreg_t mask = mask_width(width);
  rtlreg_t low = lo & mask;
  rtlreg_t expected = (low & sign_bit(width)) ? mask : 0;

  if (width == 4) {
    return hi != expected;
  }
  return ((lo >> (width * 8)) & mask) != expected;
}

make_EHelper(add) {
  rtl_add(&t2, &id_dest->val, &id_src->val);//TODO();
  operand_write(id_dest, &t2);
  update_add_flags(id_dest->val, id_src->val, t2, id_dest->width);

  print_asm_template2(add);
}

make_EHelper(sub) {
  rtl_sub(&t2, &id_dest->val, &id_src->val);
  operand_write(id_dest, &t2);
  update_sub_flags(id_dest->val, id_src->val, t2, id_dest->width);

  print_asm_template2(sub);
}

make_EHelper(cmp) {
  rtl_sub(&t2, &id_dest->val, &id_src->val);
  update_sub_flags(id_dest->val, id_src->val, t2, id_dest->width);

  print_asm_template2(cmp);
}

make_EHelper(inc) {
  rtl_addi(&t2, &id_dest->val, 1);
  operand_write(id_dest, &t2);

  rtlreg_t mask = mask_width(id_dest->width);
  rtlreg_t sign = sign_bit(id_dest->width);
  rtlreg_t d = id_dest->val & mask;
  rtlreg_t r = t2 & mask;
  set_OF((~(d ^ 1) & (d ^ r) & sign) != 0);
  rtl_update_ZFSF(&r, id_dest->width);

  print_asm_template1(inc);
}

make_EHelper(dec) {
  rtl_subi(&t2, &id_dest->val, 1);
  operand_write(id_dest, &t2);

  rtlreg_t mask = mask_width(id_dest->width);
  rtlreg_t sign = sign_bit(id_dest->width);
  rtlreg_t d = id_dest->val & mask;
  rtlreg_t r = t2 & mask;
  set_OF(((d ^ 1) & (d ^ r) & sign) != 0);
  rtl_update_ZFSF(&r, id_dest->width);

  print_asm_template1(dec);
}

make_EHelper(neg) {
  rtl_sub(&t2, &tzero, &id_dest->val);
  operand_write(id_dest, &t2);
  update_sub_flags(0, id_dest->val, t2, id_dest->width);
  
  print_asm_template1(neg);
}

make_EHelper(adc) {
  rtl_get_CF(&t1);
  rtl_add(&t2, &id_dest->val, &id_src->val);
  rtl_add(&t2, &t2, &t1);
  operand_write(id_dest, &t2);

  rtlreg_t mask = mask_width(id_dest->width);
  rtlreg_t sign = sign_bit(id_dest->width);
  rtlreg_t d = id_dest->val & mask;
  rtlreg_t s = id_src->val & mask;
  rtlreg_t r = t2 & mask;
  uint64_t sum = (uint64_t)d + s + t1;
  set_CF(sum > mask);
  set_OF((~(d ^ s) & (d ^ r) & sign) != 0);
  rtl_update_ZFSF(&r, id_dest->width);

  print_asm_template2(adc);
}

make_EHelper(sbb) {
  rtl_get_CF(&t1);
  rtl_sub(&t2, &id_dest->val, &id_src->val);
  rtl_sub(&t2, &t2, &t1);
  operand_write(id_dest, &t2);
  
  rtlreg_t mask = mask_width(id_dest->width);
  rtlreg_t sign = sign_bit(id_dest->width);
  rtlreg_t d = id_dest->val & mask;
  rtlreg_t s = id_src->val & mask;
  rtlreg_t r = t2 & mask;
  uint64_t subtrahend = (uint64_t)s + t1;
  set_CF((uint64_t)d < subtrahend);
  set_OF(((d ^ s) & (d ^ r) & sign) != 0);
  rtl_update_ZFSF(&r, id_dest->width);

  print_asm_template2(sbb);
}

make_EHelper(mul) {
  rtl_lr(&t0, R_EAX, id_dest->width);
  rtl_mul(&t0, &t1, &id_dest->val, &t0);
  rtlreg_t hi = t0, lo = t1;
  bool overflow = mul_overflow(hi, lo, id_dest->width);

  switch (id_dest->width) {
    case 1:
      rtl_sr_w(R_AX, &lo);
      break;
    case 2:
      rtl_sr_w(R_AX, &lo);
      rtl_shri(&lo, &lo, 16);
      rtl_sr_w(R_DX, &lo);
      break;
    case 4:
      rtl_sr_l(R_EDX, &hi);
      rtl_sr_l(R_EAX, &lo);
      break;
    default: assert(0);
  }
  set_CF(overflow);
  set_OF(overflow);

  print_asm_template1(mul);
}

// imul with one operand
make_EHelper(imul1) {
  rtl_lr(&t0, R_EAX, id_dest->width);
  rtl_sext(&t0, &t0, id_dest->width);
  rtl_sext(&t2, &id_dest->val, id_dest->width);
  rtl_imul(&t0, &t1, &t2, &t0);
  rtlreg_t hi = t0, lo = t1;
  bool overflow = imul_overflow(hi, lo, id_dest->width);

  switch (id_dest->width) {
    case 1:
      rtl_sr_w(R_AX, &lo);
      break;
    case 2:
      rtl_sr_w(R_AX, &lo);
      rtl_shri(&lo, &lo, 16);
      rtl_sr_w(R_DX, &lo);
      break;
    case 4:
      rtl_sr_l(R_EDX, &hi);
      rtl_sr_l(R_EAX, &lo);
      break;
    default: assert(0);
  }
  set_CF(overflow);
  set_OF(overflow);

  print_asm_template1(imul);
}

// imul with two operands
make_EHelper(imul2) {
  rtl_sext(&id_src->val, &id_src->val, id_src->width);
  rtl_sext(&id_dest->val, &id_dest->val, id_dest->width);

  rtl_imul(&t0, &t1, &id_dest->val, &id_src->val);
  operand_write(id_dest, &t1);
  bool overflow = imul_overflow(t0, t1, id_dest->width);
  set_CF(overflow);
  set_OF(overflow);

  print_asm_template2(imul);
}

// imul with three operands
make_EHelper(imul3) {
  rtl_sext(&id_src->val, &id_src->val, id_src->width);
  rtl_sext(&id_src2->val, &id_src2->val, id_dest->width);
  rtl_sext(&id_dest->val, &id_dest->val, id_dest->width);

  rtl_imul(&t0, &t1, &id_src2->val, &id_src->val);
  operand_write(id_dest, &t1);
  bool overflow = imul_overflow(t0, t1, id_dest->width);
  set_CF(overflow);
  set_OF(overflow);

  print_asm_template3(imul);
}

make_EHelper(div) {
  switch (id_dest->width) {
    case 1:
      rtl_li(&t1, 0);
      rtl_lr_w(&t0, R_AX);
      break;
    case 2:
      rtl_lr_w(&t0, R_AX);
      rtl_lr_w(&t1, R_DX);
      rtl_shli(&t1, &t1, 16);
      rtl_or(&t0, &t0, &t1);
      rtl_li(&t1, 0);
      break;
    case 4:
      rtl_lr_l(&t0, R_EAX);
      rtl_lr_l(&t1, R_EDX);
      break;
    default: assert(0);
  }

  rtl_div(&t2, &t3, &t1, &t0, &id_dest->val);

  rtl_sr(R_EAX, id_dest->width, &t2);
  if (id_dest->width == 1) {
    rtl_sr_b(R_AH, &t3);
  }
  else {
    rtl_sr(R_EDX, id_dest->width, &t3);
  }

  print_asm_template1(div);
}

make_EHelper(idiv) {
  rtl_sext(&id_dest->val, &id_dest->val, id_dest->width);

  switch (id_dest->width) {
    case 1:
      rtl_lr_w(&t0, R_AX);
      rtl_sext(&t0, &t0, 2);
      rtl_msb(&t1, &t0, 4);
      rtl_sub(&t1, &tzero, &t1);
      break;
    case 2:
      rtl_lr_w(&t0, R_AX);
      rtl_lr_w(&t1, R_DX);
      rtl_shli(&t1, &t1, 16);
      rtl_or(&t0, &t0, &t1);
      rtl_msb(&t1, &t0, 4);
      rtl_sub(&t1, &tzero, &t1);
      break;
    case 4:
      rtl_lr_l(&t0, R_EAX);
      rtl_lr_l(&t1, R_EDX);
      break;
    default: assert(0);
  }

  rtl_idiv(&t2, &t3, &t1, &t0, &id_dest->val);

  rtl_sr(R_EAX, id_dest->width, &t2);
  if (id_dest->width == 1) {
    rtl_sr_b(R_AH, &t3);
  }
  else {
    rtl_sr(R_EDX, id_dest->width, &t3);
  }

  print_asm_template1(idiv);
}
