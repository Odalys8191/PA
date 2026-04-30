#include "nemu.h"
#include <stdlib.h>
#include <string.h>
/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <sys/types.h>
#include <regex.h>

enum {
  TK_NOTYPE = 256, TK_EQ,

  /* TODO: Add more token types */
  TK_NEQ, TK_AND, TK_OR, TK_NOT, TK_DEREF, 

  TK_DEC, TK_HEX, TK_REG, TK_NEG
};

static struct rule {
  char *regex;
  int token_type;
} rules[] = {

  /* TODO: Add more rules.
   * Pay attention to the precedence level of different rules.
   */

  {" +", TK_NOTYPE},    // spaces
  {"0x[0-9a-fA-F]+", TK_HEX},  //hexadecimal number;
  {"[0-9]+", TK_DEC}, // decimal number
  {"\\$[a-zA-Z]+[0-9]*", TK_REG},
  {"\\+", '+'}, 
  {"\\-", '-'}, 
  {"\\*", '*'},
  {"\\/", '/'},
  {"\\(", '('},
  {"\\)", ')'},
  {"==",TK_EQ}, 
  {"!=", TK_NEQ}, 
  {"&&", TK_AND},
  {"\\|\\|", TK_OR},
  {"!", TK_NOT}
};

#define NR_REGEX (sizeof(rules) / sizeof(rules[0]) )

static regex_t re[NR_REGEX];

/* Rules are used for many times.
 * Therefore we compile them only once before any usage.
 */
void init_regex() {
  int i;
  char error_msg[128];
  int ret;

  for (i = 0; i < NR_REGEX; i++) {
    ret = regcomp(&re[i], rules[i].regex, REG_EXTENDED);
    if (ret != 0) {
      regerror(ret, &re[i], error_msg, 128);
      panic("regex compilation failed: %s\n%s", error_msg, rules[i].regex);
    }
  }
}

typedef struct token {
  int type;
  char str[32];
} Token;

Token tokens[32];
int nr_token;

static bool make_token(char *e) { // get every token, but most 32 tokens
  int position = 0;
  int i;
  regmatch_t pmatch;

  nr_token = 0;

  while (e[position] != '\0') {
    /* Try all rules one by one. */
    for (i = 0; i < NR_REGEX; i ++) {
      if (regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
        char *substr_start = e + position;
        int substr_len = pmatch.rm_eo;

        Log("match rules[%d] = \"%s\" at position %d with len %d: %.*s",
            i, rules[i].regex, position, substr_len, substr_len, substr_start);
        position += substr_len;

        /* TODO: Now a new token is recognized with rules[i]. Add codes
         * to record the token in the array `tokens'. For certain types
         * of tokens, some extra actions should be performed.
         */

        /*switch (rules[i].token_type) {
          default: TODO();
        }
        break;
	*/
	if (rules[i].token_type == TK_NOTYPE) {
	  continue; //space
	}
	if (nr_token >= 32) {
	  printf("To many tokens\n"); return false;
	}
	tokens[nr_token].type = rules[i].token_type;
	if (substr_len >= 32) substr_len--;
	strncpy(tokens[nr_token].str, substr_start, substr_len);
	tokens[nr_token].str[substr_len] = '\0';
	nr_token++;
	break;
      }
    }

    if (i == NR_REGEX) {
      printf("no match at position %d\n%s\n%*.s^\n", position, e, position, "");
      return false;
    }
  }

  return true;
}

static bool check_p (int l, int r) { // check token l to r satisfied (), and make simplified 
  int cnt = 0;
  for (int i = l; i <= r; ++i) {
    if (tokens[i].type == '(') ++cnt;
    else if (tokens[i].type == ')') {--cnt; if (cnt < 0) return false;}
  }
  if (cnt != 0) return false;
  //if (tokens[l].type == '(' && tokens[r].type == ')' ) return check_p(l + 1, r - 1); // ??? make sense?
  return true;
}

static int get_priority (int token_type) { // sure for this use "int"
  switch (token_type) {
    case TK_NOT:
    case TK_DEREF:
    case TK_NEG:
      return 4;
    case '*':
    case '/':
      return 3;
    case '+':
    case '-':
      return 2;
    case TK_EQ:
    case TK_NEQ:
      return 1;
    case TK_AND:
      return 0;
    case TK_OR:
      return -1;
    default:
      return -2;
  }
}

static int find_dominant_operator (int l, int r) {
  int dominant = -1;
  int min_pri = 10;
  int cnt = 0;

  for (int i = l; i <= r; ++i) {
    if (tokens[i].type == '(') cnt++;
    else if (tokens[i].type == ')') cnt--;
    else if (cnt == 0) {
      int pri = get_priority(tokens[i].type);
      if (pri < min_pri && pri >= 0) {
        min_pri = pri;
	dominant = i;
      }
    }  
  }
  return dominant;
}

static bool is_unary (int type) {
  return type == TK_NOT || type == TK_DEREF || type == TK_NEG;
}

static uint32_t eval (int l, int r) {
  if (l > r) {
    panic("L must less than r");
  }
  else if (l == r) {
    Token *token = &tokens[l];
    switch (token->type) {
      case TK_DEC:
		return atoi(token->str);
      case TK_HEX:
		return strtoul(token->str, NULL, 16);
      case TK_REG:
		if (strcmp(token->str, "$eax") == 0) return cpu.eax;
   		if (strcmp(token->str, "$ecx") == 0) return cpu.ecx;
		if (strcmp(token->str, "$edx") == 0) return cpu.edx;
		if (strcmp(token->str, "$ebx") == 0) return cpu.ebx;
		
		if (strcmp(token->str, "$esp") == 0) return cpu.esp;
		if (strcmp(token->str, "$ebp") == 0) return cpu.ebp;
		if (strcmp(token->str, "$esi") == 0) return cpu.esi;
		if (strcmp(token->str, "$edi") == 0) return cpu.edi;
		if (strcmp(token->str, "$eip") == 0) return cpu.eip;
        
		if (strcmp(token->str, "$ax") == 0) return (uint16_t)cpu.ax;
        if (strcmp(token->str, "$cx") == 0) return (uint16_t)cpu.cx;
        if (strcmp(token->str, "$dx") == 0) return (uint16_t)cpu.dx;
        if (strcmp(token->str, "$bx") == 0) return (uint16_t)cpu.bx;
        if (strcmp(token->str, "$sp") == 0) return (uint16_t)cpu.sp;
        if (strcmp(token->str, "$bp") == 0) return (uint16_t)cpu.bp;
        if (strcmp(token->str, "$si") == 0) return (uint16_t)cpu.si;
        if (strcmp(token->str, "$di") == 0) return (uint16_t)cpu.di;
        if (strcmp(token->str, "$al") == 0) return (uint8_t)cpu.al;
        if (strcmp(token->str, "$cl") == 0) return (uint8_t)cpu.cl;
        if (strcmp(token->str, "$dl") == 0) return (uint8_t)cpu.dl;
        if (strcmp(token->str, "$bl") == 0) return (uint8_t)cpu.bl;
        if (strcmp(token->str, "$ah") == 0) return (uint8_t)cpu.ah;
        if (strcmp(token->str, "$ch") == 0) return (uint8_t)cpu.ch;
        if (strcmp(token->str, "$dh") == 0) return (uint8_t)cpu.dh;
        if (strcmp(token->str, "$bh") == 0) return (uint8_t)cpu.bh;
		panic("Unknown register");
		default:
		  panic("Unknown token");
	}
  } else if ( check_p (l + 1, r - 1) && tokens[l].type == '(' && tokens[r].type == ')' ) return eval(l + 1, r - 1);
  else if (is_unary(tokens[l].type)) {
    uint32_t val = eval(l + 1, r);
    switch (tokens[l].type) {
      case TK_NOT: return !val;
      case TK_DEREF: return vaddr_read(val, 4);
      case TK_NEG: return -val;
      default: panic("Unknown unary operator");
    }
  } 
  else {
    int op = find_dominant_operator(l, r);
    if (op == -1) {
      panic("Bad expression");
    }
    uint32_t val1 = eval(l, op - 1);
    uint32_t val2 = eval(op + 1, r);

    switch (tokens[op].type) {
      case '+': return val1 + val2;
      case '-': return val1 - val2;
      case '*': return val1 * val2;
      case '/':
        if (val2 == 0) panic("Division by zero");
        return val1 / val2;
      case TK_EQ: return val1 == val2;
      case TK_NEQ: return val1 != val2;
      case TK_AND: return val1 && val2;
      case TK_OR: return val1 || val2;
      default: panic("Bad operator: %d", tokens[op].type);
    }
  }
  return 0;
}

uint32_t expr(char *e, bool *success) {
  if (!make_token(e)) {
    *success = false;
    return 0;
  }

  /* TODO: Insert codes to evaluate the expression. */
  for (int i = 0; i < nr_token; i++) {
    if (tokens[i].type == '-') {
      if (i == 0 || (tokens[i - 1].type != TK_DEC && tokens[i - 1].type != TK_HEX && tokens[i - 1].type != TK_REG && tokens[i - 1].type != ')')) {
        tokens[i].type = TK_NEG;
      }
    } else if (tokens[i].type == '*') {
	  if (i == 0 || (tokens[i - 1].type != TK_DEC && tokens[i - 1].type != TK_HEX &&
          tokens[i - 1].type != TK_REG && tokens[i - 1].type != ')' && tokens[i - 1].type != TK_DEREF && tokens[i - 1].type != TK_NEG)) {
        tokens[i].type = TK_DEREF;
      }
    }
  }

  uint32_t result = eval(0, nr_token - 1);
  *success = true;
  return result;
}
