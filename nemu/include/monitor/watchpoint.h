#ifndef __WATCHPOINT_H__
#define __WATCHPOINT_H__

#include "common.h"

typedef struct watchpoint {
  int NO;
  struct watchpoint *next;

  /* TODO: Add more members if necessary */
  char expr[128];
  uint32_t old_value; 

} WP;

WP* new_wp(char *expr);
void free_wp(WP *wp);
void check_wp();
void list_wp();
WP* find_wp(int no);
void init_wp_pool();

#endif
