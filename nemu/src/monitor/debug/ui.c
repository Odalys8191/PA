#include "monitor/monitor.h"
#include "monitor/expr.h"
#include "monitor/watchpoint.h"
#include "nemu.h"

#include <stdlib.h>
#include <readline/readline.h>
#include <readline/history.h>

void cpu_exec(uint64_t);

/* We use the `readline' library to provide more flexibility to read from stdin. */
char* rl_gets() {
  static char *line_read = NULL;

  if (line_read) {
    free(line_read);
    line_read = NULL;
  }

  line_read = readline("(nemu) ");

  if (line_read && *line_read) {
    add_history(line_read);
  }

  return line_read;
}

static int cmd_c(char *args) {
  cpu_exec(-1);
  return 0;
}

static int cmd_q(char *args) {
  return -1;
}

static int cmd_help(char *args);

static int cmd_si(char *args);
static int cmd_info(char *args);
static int cmd_x(char *args);
static int cmd_watch(char *args);
static int cmd_d(char *args);
static int cmd_p(char *args);
static struct {
  char *name;
  char *description;
  int (*handler) (char *);
} cmd_table [] = {
  { "help", "Display informations about all supported commands", cmd_help },
  { "c", "Continue the execution of the program", cmd_c },
  { "q", "Exit NEMU", cmd_q },
  { "si", "process n times execution", cmd_si},
  { "info", "print the register/watchpoint state", cmd_info},
  { "x", "scan and output", cmd_x}, 
  { "w", "set watch point", cmd_watch},
  { "d", "delete watchpoint", cmd_d},
  { "p", "print the value of expression", cmd_p} 

  /* TODO: Add more commands */

};

#define NR_CMD (sizeof(cmd_table) / sizeof(cmd_table[0]))

static int cmd_help(char *args) {
  /* extract the first argument */
  char *arg = strtok(NULL, " ");
  int i;

  if (arg == NULL) {
    /* no argument given */
    for (i = 0; i < NR_CMD; i ++) {
      printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
    }
  }
  else {
    for (i = 0; i < NR_CMD; i ++) {
      if (strcmp(arg, cmd_table[i].name) == 0) {
        printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
        return 0;
      }
    }
    printf("Unknown command '%s'\n", arg);
  }
  return 0;
}

static int cmd_si(char *args) {
  int n = 1;
  if (args) {
    n = atoi(args);
  }
  cpu_exec(n);
  return 0;
}

static int cmd_info(char *args) {
  char *arg = strtok(args, " ");
  if (arg && strcmp(arg, "r") == 0) {
    printf("eax: 0x%08x  ecx: 0x%08x  edx: 0x%08x  ebx: 0x%08x\n",
           cpu.eax, cpu.ecx, cpu.edx, cpu.ebx);
    printf("esp: 0x%08x  ebp: 0x%08x  esi: 0x%08x  edi: 0x%08x\n",
           cpu.esp, cpu.ebp, cpu.esi, cpu.edi);
    printf("eip: 0x%08x\n", cpu.eip);

    printf("ax: 0x%04x  cx: 0x%04x  dx: 0x%04x  bx: 0x%04x\n",
           (uint16_t)cpu.ax, (uint16_t)cpu.cx, (uint16_t)cpu.dx, (uint16_t)cpu.bx);
    printf("sp: 0x%04x  bp: 0x%04x  si: 0x%04x  di: 0x%04x\n",
           (uint16_t)cpu.sp, (uint16_t)cpu.bp, (uint16_t)cpu.si, (uint16_t)cpu.di);
  } else if (arg && strcmp(arg, "w") == 0) {
    list_wp(); 
  }
  return 0;
}
static int cmd_x(char *args) {
  if (!args) {
    printf("need args\n");
    return 0;
  }
  
  char *n_str = strtok(args, " ");
  char *addr_str = strtok(NULL, "");
  
  if (!n_str || !addr_str) {
    printf("need args\n");
    return 0;
  }
  
  int n = atoi(n_str);
  bool success;
  uint32_t addr = expr(addr_str, &success); //strtoul(addr_str, NULL, 16);
  
  if (!success) return printf("Bad expression: %s\n", addr_str), 0;
  printf ("Memory from 0x%08x:\n", addr);

  for (int i = 0; i < n; i++) {
    if (i % 4 == 0) {
      printf("0x%08x:", addr + i * 4);
    }
    uint32_t value = vaddr_read(addr + i * 4, 4);
    printf(" 0x%08x", value);
    if (i % 4 == 3) {
      printf("\n");
    }
  }
  if (n % 4 != 0) {
    printf("\n");
  }
  return 0;
}
static int cmd_p (char *args) {
  if (!args) return printf ("need args\n"), 0;
  bool success;
  uint32_t result = expr(args, &success); 
  if (!success) return printf("Bad expression: %s\n", args), 0;
  printf ("0x%08x (%u)\n", result, result);
  return 0;
}
static int cmd_watch(char *args) {
  if (!args) {
    printf("Need args");
    return 0;
  }
  WP *wp = new_wp(args);
  if (wp == NULL) {
    printf ("Failed to set watchpoints\n");
  }
  else {
    printf ("Watchpoint %d set: %s = %d\n", wp->NO, wp->expr, wp->old_value);
  }
  return 0;
}

static int cmd_d(char *args) {
  if (!args) { printf ("Need args\n"); return 0;}
  int no = atoi(args);
  WP *wp = find_wp(no);
  if (wp == NULL) {
    printf("Watchpoint %d not found\n", no);
  } else {
    free_wp(wp);
    printf("Watchpoint %d deleted\n", no);
  }
  return 0;
}

void ui_mainloop(int is_batch_mode) {
  if (is_batch_mode) {
    cmd_c(NULL);
    return;
  }

  while (1) {
    char *str = rl_gets();
    char *str_end = str + strlen(str);

    /* extract the first token as the command */
    char *cmd = strtok(str, " ");
    if (cmd == NULL) { continue; }

    /* treat the remaining string as the arguments,
     * which may need further parsing
     */
    char *args = cmd + strlen(cmd) + 1;
    if (args >= str_end) {
      args = NULL;
    }

#ifdef HAS_IOE
    extern void sdl_clear_event_queue(void);
    sdl_clear_event_queue();
#endif

    int i;
    for (i = 0; i < NR_CMD; i ++) {
      if (strcmp(cmd, cmd_table[i].name) == 0) {
        if (cmd_table[i].handler(args) < 0) { return; }
        break;
      }
    }

    if (i == NR_CMD) { printf("Unknown command '%s'\n", cmd); }
  }
}
