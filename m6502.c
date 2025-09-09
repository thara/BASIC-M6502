/*
 * Microsoft BASIC for 6502 Version 1.1 - C Implementation
 * Copyright 1976-1978 by Microsoft (Original Assembly)
 * C translation for educational purposes
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <ctype.h>
#include <setjmp.h>

/* Configuration constants */
#define LINLEN 72               /* Terminal line length */
#define BUFLEN 72               /* Input buffer size */
#define STRSIZ 3                /* Bytes per string descriptor */
#define NUMTMP 3                /* Number of string temporaries */
#define NUMLEV 23               /* Number of stack levels */
#define MEMORY_SIZE 65536       /* 64K memory */
#define STACK_SIZE 256          /* Stack size */
#define MAX_VARS 256            /* Maximum number of variables */
#define MAX_ARRAYS 64           /* Maximum number of arrays */
#define MAX_STRINGS 1024        /* Maximum string space */

/* Token definitions for BASIC keywords */
typedef enum {
    TOK_END = 0x80,
    TOK_FOR,
    TOK_NEXT,
    TOK_DATA,
    TOK_INPUT,
    TOK_DIM,
    TOK_READ,
    TOK_LET,
    TOK_GOTO,
    TOK_RUN,
    TOK_IF,
    TOK_RESTORE,
    TOK_GOSUB,
    TOK_RETURN,
    TOK_REM,
    TOK_STOP,
    TOK_ON,
    TOK_NULL,
    TOK_WAIT,
    TOK_LOAD,
    TOK_SAVE,
    TOK_VERIFY,
    TOK_DEF,
    TOK_POKE,
    TOK_PRINT,
    TOK_CONT,
    TOK_LIST,
    TOK_CLEAR,
    TOK_GET,
    TOK_NEW,
    /* Functions */
    TOK_TAB,
    TOK_TO,
    TOK_FN,
    TOK_SPC,
    TOK_THEN,
    TOK_NOT,
    TOK_STEP,
    TOK_PLUS,
    TOK_MINUS,
    TOK_MULTIPLY,
    TOK_DIVIDE,
    TOK_POWER,
    TOK_AND,
    TOK_OR,
    TOK_GREATER,
    TOK_EQUAL,
    TOK_LESS,
    TOK_SGN,
    TOK_INT,
    TOK_ABS,
    TOK_USR,
    TOK_FRE,
    TOK_POS,
    TOK_SQR,
    TOK_RND,
    TOK_LOG,
    TOK_EXP,
    TOK_COS,
    TOK_SIN,
    TOK_TAN,
    TOK_ATN,
    TOK_PEEK,
    TOK_LEN,
    TOK_STR,
    TOK_VAL,
    TOK_ASC,
    TOK_CHR,
    TOK_LEFT,
    TOK_RIGHT,
    TOK_MID
} Token;

/* Error codes */
typedef enum {
    ERR_NONE = 0,
    ERR_NEXT_WITHOUT_FOR,
    ERR_SYNTAX,
    ERR_RETURN_WITHOUT_GOSUB,
    ERR_OUT_OF_DATA,
    ERR_ILLEGAL_FUNCTION_CALL,
    ERR_OVERFLOW,
    ERR_OUT_OF_MEMORY,
    ERR_UNDEFINED_LINE,
    ERR_SUBSCRIPT_OUT_OF_RANGE,
    ERR_REDIMENSIONED_ARRAY,
    ERR_DIVISION_BY_ZERO,
    ERR_ILLEGAL_DIRECT,
    ERR_TYPE_MISMATCH,
    ERR_OUT_OF_STRING_SPACE,
    ERR_STRING_TOO_LONG,
    ERR_STRING_FORMULA_TOO_COMPLEX,
    ERR_CANT_CONTINUE,
    ERR_UNDEFINED_FUNCTION
} ErrorCode;

/* Variable types */
typedef enum {
    VAR_NUMERIC = 0,
    VAR_STRING = 1,
    VAR_INTEGER = 2
} VarType;

/* Floating point representation */
typedef struct {
    uint8_t exponent;       /* Biased exponent */
    uint8_t mantissa[4];    /* Mantissa bytes (normalized) */
    int8_t sign;            /* Sign: 0 for positive, -1 for negative */
} Float;

/* String descriptor */
typedef struct {
    uint8_t length;         /* String length */
    uint16_t address;       /* Pointer to string data */
} StringDesc;

/* Variable structure */
typedef struct {
    char name[2];           /* Variable name (2 chars) */
    VarType type;           /* Variable type */
    union {
        Float num_val;      /* Numeric value */
        StringDesc str_val; /* String value */
        int16_t int_val;    /* Integer value */
    } value;
} Variable;

/* Array structure */
typedef struct {
    char name[2];           /* Array name */
    VarType type;           /* Array type */
    uint8_t dimensions;     /* Number of dimensions */
    uint16_t *dim_sizes;    /* Size of each dimension */
    void *data;             /* Pointer to array data */
    uint16_t total_size;    /* Total size in bytes */
} Array;

/* Program line structure */
typedef struct ProgramLine {
    struct ProgramLine *next;   /* Pointer to next line */
    uint16_t line_number;       /* Line number */
    char *text;                 /* Tokenized line text */
} ProgramLine;

/* FOR loop stack entry */
typedef struct {
    Variable *var;          /* Loop variable pointer */
    Float end_val;          /* End value */
    Float step_val;         /* Step value */
    char *loop_addr;        /* Address to return to */
    uint16_t line_num;      /* Line number of FOR */
} ForEntry;

/* GOSUB stack entry */
typedef struct {
    char *return_addr;      /* Return address */
    uint16_t line_num;      /* Line number of GOSUB */
} GosubEntry;

/* Expression evaluation stack */
typedef struct {
    VarType type;
    union {
        Float num_val;
        StringDesc str_val;
        int16_t int_val;
    } value;
} ExprValue;

/* BASIC interpreter state */
typedef struct {
    /* Memory pointers */
    uint8_t memory[MEMORY_SIZE];   /* Main memory */
    ProgramLine *program;           /* Program linked list */
    Variable *variables;            /* Simple variables */
    uint16_t var_count;             /* Number of variables */
    Array *arrays;                  /* Array variables */
    uint16_t array_count;           /* Number of arrays */
    
    /* String space management */
    char *string_space;             /* String storage area */
    uint16_t string_top;            /* Top of string space */
    uint16_t string_free;           /* Free string pointer */
    
    /* Execution state */
    char *txt_ptr;                  /* Current text pointer */
    uint16_t current_line;          /* Current line number */
    uint16_t old_line;              /* Previous line number */
    char *old_txt;                  /* Previous text pointer */
    
    /* DATA/READ state */
    char *data_ptr;                 /* DATA pointer */
    uint16_t data_line;             /* DATA line number */
    
    /* Stack management */
    ForEntry for_stack[32];         /* FOR loop stack */
    uint8_t for_sp;                 /* FOR stack pointer */
    GosubEntry gosub_stack[32];     /* GOSUB stack */
    uint8_t gosub_sp;               /* GOSUB stack pointer */
    
    /* Expression evaluation */
    ExprValue expr_stack[32];       /* Expression stack */
    uint8_t expr_sp;                /* Expression stack pointer */
    Float fac;                      /* Floating accumulator */
    Float arg;                      /* Floating argument */
    
    /* Input/Output */
    char input_buffer[BUFLEN];      /* Input buffer */
    uint8_t term_pos;               /* Terminal position */
    uint8_t line_width;             /* Line width */
    
    /* Flags */
    bool direct_mode;               /* Direct mode flag */
    bool trace_flag;                /* TRACE flag */
    bool stop_flag;                 /* Program stopped */
    VarType val_type;               /* Current value type */
    
    /* Error handling */
    ErrorCode last_error;           /* Last error code */
    jmp_buf error_jmp;              /* Error recovery */
    
    /* Random number state */
    uint32_t rnd_seed;              /* Random seed */
} BasicState;

/* Global interpreter state */
static BasicState basic;

/* Forward declarations */
static void init_basic(void);
static void main_loop(void);
static void execute_line(char *line);
static void execute_statement(void);
static ExprValue evaluate_expression(void);
static Variable* find_variable(const char *name, VarType type);
static Variable* create_variable(const char *name, VarType type);
static Array* find_array(const char *name);
static Array* create_array(const char *name, VarType type, int dims, uint16_t *sizes);
static void error(ErrorCode err);
static void print_error(ErrorCode err);
static char* tokenize_line(const char *input);
static void list_program(void);
static void new_program(void);
static void run_program(void);
static void add_line(uint16_t line_num, const char *text);
static void delete_line(uint16_t line_num);
static ProgramLine* find_line(uint16_t line_num);

/* Floating point operations */
static Float float_add(Float a, Float b);
static Float float_sub(Float a, Float b);
static Float float_mul(Float a, Float b);
static Float float_div(Float a, Float b);
static Float float_pow(Float a, Float b);
static int float_cmp(Float a, Float b);
static Float int_to_float(int16_t val);
static int16_t float_to_int(Float val);
static Float str_to_float(const char *str);
static char* float_to_str(Float val);
static void normalize_float(Float *f);

/* String operations */
static StringDesc string_concat(StringDesc a, StringDesc b);
static StringDesc string_left(StringDesc s, int n);
static StringDesc string_right(StringDesc s, int n);
static StringDesc string_mid(StringDesc s, int start, int len);
static char* alloc_string(int len);
static void free_string(StringDesc *s);
static void garbage_collect(void);

/* Statement handlers */
static void stmt_let(void);
static void stmt_print(void);
static void stmt_input(void);
static void stmt_goto(void);
static void stmt_if(void);
static void stmt_for(void);
static void stmt_next(void);
static void stmt_gosub(void);
static void stmt_return(void);
static void stmt_dim(void);
static void stmt_read(void);
static void stmt_data(void);
static void stmt_restore(void);
static void stmt_stop(void);
static void stmt_end(void);
static void stmt_rem(void);
static void stmt_poke(void);
static void stmt_clear(void);
static void stmt_list(void);
static void stmt_new(void);
static void stmt_run(void);
static void stmt_cont(void);

/* Function handlers */
static Float func_sin(Float x);
static Float func_cos(Float x);
static Float func_tan(Float x);
static Float func_atn(Float x);
static Float func_exp(Float x);
static Float func_log(Float x);
static Float func_sqr(Float x);
static Float func_abs(Float x);
static Float func_int(Float x);
static Float func_sgn(Float x);
static Float func_rnd(Float x);
static int16_t func_peek(uint16_t addr);
static int func_len(StringDesc s);
static int func_asc(StringDesc s);
static StringDesc func_chr(int val);
static StringDesc func_str(Float val);
static Float func_val(StringDesc s);

/* I/O routines */
static char getch(void);
static void putch(char c);
static void print_string(const char *s);
static void print_number(Float n);
static char* input_line(void);
static void print_newline(void);

/* Character and token handling */
static char chrget(void);
static char chrgot(void);
static void skip_spaces(void);
static bool is_digit(char c);
static bool is_alpha(char c);
static bool is_alnum(char c);
static Token get_token(void);
static void sync_chr(char expected);

/* Memory management */
static void* alloc_mem(size_t size);
static void free_mem(void *ptr);
static void clear_memory(void);

/* Main entry point */
int main(int argc, char *argv[]) {
    init_basic();
    
    print_string("Microsoft BASIC for 6502 V1.1\n");
    print_string("Copyright 1976-1978 by Microsoft\n");
    print_string("C Implementation\n\n");
    
    /* Calculate free memory */
    uint16_t free_bytes = MEMORY_SIZE - sizeof(BasicState);
    printf("%d BYTES FREE\n\n", free_bytes);
    
    print_string("READY\n");
    
    main_loop();
    
    return 0;
}

/* Initialize BASIC interpreter */
static void init_basic(void) {
    memset(&basic, 0, sizeof(BasicState));
    
    /* Initialize memory pointers */
    basic.variables = (Variable*)malloc(MAX_VARS * sizeof(Variable));
    basic.arrays = (Array*)malloc(MAX_ARRAYS * sizeof(Array));
    basic.string_space = (char*)malloc(MAX_STRINGS);
    
    /* Initialize state */
    basic.var_count = 0;
    basic.array_count = 0;
    basic.string_top = MAX_STRINGS;
    basic.string_free = 0;
    basic.current_line = 0xFFFF;  /* Direct mode */
    basic.direct_mode = true;
    basic.line_width = LINLEN;
    basic.rnd_seed = 0x804F52C7;  /* Initial random seed */
    
    /* Clear stacks */
    basic.for_sp = 0;
    basic.gosub_sp = 0;
    basic.expr_sp = 0;
}

/* Main interpreter loop */
static void main_loop(void) {
    char *line;
    
    while (1) {
        /* Set error recovery point */
        if (setjmp(basic.error_jmp) != 0) {
            /* Error occurred - print error and continue */
            print_error(basic.last_error);
            if (basic.current_line != 0xFFFF) {
                printf(" IN %d", basic.current_line);
            }
            print_newline();
            print_string("READY\n");
            basic.direct_mode = true;
        }
        
        /* Get input line */
        line = input_line();
        if (!line) break;  /* EOF */
        
        /* Check if line starts with number (program line) */
        if (is_digit(line[0])) {
            /* Parse line number */
            uint16_t line_num = 0;
            char *p = line;
            while (is_digit(*p)) {
                line_num = line_num * 10 + (*p - '0');
                p++;
            }
            
            /* Skip spaces after line number */
            while (*p == ' ') p++;
            
            /* Add or delete line */
            if (*p == '\0') {
                delete_line(line_num);
            } else {
                add_line(line_num, p);
            }
        } else {
            /* Direct statement */
            basic.direct_mode = true;
            basic.current_line = 0xFFFF;
            execute_line(line);
        }
    }
}

/* Execute a line of BASIC code */
static void execute_line(char *line) {
    /* Tokenize the line */
    char *tokenized = tokenize_line(line);
    basic.txt_ptr = tokenized;
    
    /* Execute statements */
    while (*basic.txt_ptr != '\0') {
        execute_statement();
        
        /* Check for colon separator */
        if (*basic.txt_ptr == ':') {
            basic.txt_ptr++;
        } else if (*basic.txt_ptr != '\0') {
            error(ERR_SYNTAX);
        }
    }
    
    free(tokenized);
}

/* Execute a single statement */
static void execute_statement(void) {
    Token tok = get_token();
    
    switch (tok) {
        case TOK_LET:
            stmt_let();
            break;
        case TOK_PRINT:
            stmt_print();
            break;
        case TOK_INPUT:
            stmt_input();
            break;
        case TOK_GOTO:
            stmt_goto();
            break;
        case TOK_IF:
            stmt_if();
            break;
        case TOK_FOR:
            stmt_for();
            break;
        case TOK_NEXT:
            stmt_next();
            break;
        case TOK_GOSUB:
            stmt_gosub();
            break;
        case TOK_RETURN:
            stmt_return();
            break;
        case TOK_DIM:
            stmt_dim();
            break;
        case TOK_READ:
            stmt_read();
            break;
        case TOK_DATA:
            stmt_data();
            break;
        case TOK_RESTORE:
            stmt_restore();
            break;
        case TOK_STOP:
            stmt_stop();
            break;
        case TOK_END:
            stmt_end();
            break;
        case TOK_REM:
            stmt_rem();
            break;
        case TOK_POKE:
            stmt_poke();
            break;
        case TOK_CLEAR:
            stmt_clear();
            break;
        case TOK_LIST:
            stmt_list();
            break;
        case TOK_NEW:
            stmt_new();
            break;
        case TOK_RUN:
            stmt_run();
            break;
        case TOK_CONT:
            stmt_cont();
            break;
        default:
            /* Assume assignment if not a keyword */
            basic.txt_ptr--;  /* Back up */
            stmt_let();
            break;
    }
}

/* LET statement */
static void stmt_let(void) {
    char var_name[3];
    VarType var_type;
    
    /* Get variable name */
    if (!is_alpha(*basic.txt_ptr)) {
        error(ERR_SYNTAX);
    }
    
    var_name[0] = *basic.txt_ptr++;
    if (is_alnum(*basic.txt_ptr)) {
        var_name[1] = *basic.txt_ptr++;
    } else {
        var_name[1] = '\0';
    }
    var_name[2] = '\0';
    
    /* Check for type suffix */
    if (*basic.txt_ptr == '$') {
        var_type = VAR_STRING;
        basic.txt_ptr++;
    } else if (*basic.txt_ptr == '%') {
        var_type = VAR_INTEGER;
        basic.txt_ptr++;
    } else {
        var_type = VAR_NUMERIC;
    }
    
    /* Find or create variable */
    Variable *var = find_variable(var_name, var_type);
    if (!var) {
        var = create_variable(var_name, var_type);
    }
    
    /* Expect = */
    skip_spaces();
    if (*basic.txt_ptr != '=') {
        error(ERR_SYNTAX);
    }
    basic.txt_ptr++;
    
    /* Evaluate expression */
    ExprValue result = evaluate_expression();
    
    /* Type check and assign */
    if (var_type != result.type) {
        /* Type conversion */
        if (var_type == VAR_NUMERIC && result.type == VAR_INTEGER) {
            result.value.num_val = int_to_float(result.value.int_val);
        } else if (var_type == VAR_INTEGER && result.type == VAR_NUMERIC) {
            result.value.int_val = float_to_int(result.value.num_val);
        } else {
            error(ERR_TYPE_MISMATCH);
        }
    }
    
    /* Store value */
    if (var_type == VAR_STRING) {
        var->value.str_val = result.value.str_val;
    } else if (var_type == VAR_INTEGER) {
        var->value.int_val = result.value.int_val;
    } else {
        var->value.num_val = result.value.num_val;
    }
}

/* PRINT statement */
static void stmt_print(void) {
    bool newline = true;
    
    skip_spaces();
    
    while (*basic.txt_ptr != '\0' && *basic.txt_ptr != ':') {
        if (*basic.txt_ptr == '"') {
            /* Print string literal */
            basic.txt_ptr++;
            while (*basic.txt_ptr != '"' && *basic.txt_ptr != '\0') {
                putch(*basic.txt_ptr++);
                basic.term_pos++;
            }
            if (*basic.txt_ptr == '"') {
                basic.txt_ptr++;
            }
        } else if (*basic.txt_ptr == ';') {
            /* Suppress newline */
            newline = false;
            basic.txt_ptr++;
        } else if (*basic.txt_ptr == ',') {
            /* Tab to next zone */
            int zone_width = 14;
            int next_zone = ((basic.term_pos / zone_width) + 1) * zone_width;
            while (basic.term_pos < next_zone) {
                putch(' ');
                basic.term_pos++;
            }
            basic.txt_ptr++;
        } else {
            /* Evaluate and print expression */
            ExprValue result = evaluate_expression();
            
            if (result.type == VAR_STRING) {
                /* Print string */
                char *str = basic.string_space + result.value.str_val.address;
                for (int i = 0; i < result.value.str_val.length; i++) {
                    putch(str[i]);
                    basic.term_pos++;
                }
            } else if (result.type == VAR_INTEGER) {
                /* Print integer */
                printf("%d", result.value.int_val);
                basic.term_pos += snprintf(NULL, 0, "%d", result.value.int_val);
            } else {
                /* Print float */
                print_number(result.value.num_val);
            }
            
            /* Check for separator */
            skip_spaces();
            if (*basic.txt_ptr == ';') {
                newline = false;
                basic.txt_ptr++;
            } else if (*basic.txt_ptr == ',') {
                newline = false;
                basic.txt_ptr++;
                /* Tab to next zone */
                int zone_width = 14;
                int next_zone = ((basic.term_pos / zone_width) + 1) * zone_width;
                while (basic.term_pos < next_zone) {
                    putch(' ');
                    basic.term_pos++;
                }
            }
        }
        
        skip_spaces();
    }
    
    if (newline) {
        print_newline();
    }
}

/* Error handling */
static void error(ErrorCode err) {
    basic.last_error = err;
    longjmp(basic.error_jmp, 1);
}

/* Print error message */
static void print_error(ErrorCode err) {
    printf("?");
    switch (err) {
        case ERR_NEXT_WITHOUT_FOR:
            printf("NEXT WITHOUT FOR");
            break;
        case ERR_SYNTAX:
            printf("SYNTAX ERROR");
            break;
        case ERR_RETURN_WITHOUT_GOSUB:
            printf("RETURN WITHOUT GOSUB");
            break;
        case ERR_OUT_OF_DATA:
            printf("OUT OF DATA");
            break;
        case ERR_ILLEGAL_FUNCTION_CALL:
            printf("ILLEGAL FUNCTION CALL");
            break;
        case ERR_OVERFLOW:
            printf("OVERFLOW");
            break;
        case ERR_OUT_OF_MEMORY:
            printf("OUT OF MEMORY");
            break;
        case ERR_UNDEFINED_LINE:
            printf("UNDEFINED LINE");
            break;
        case ERR_SUBSCRIPT_OUT_OF_RANGE:
            printf("SUBSCRIPT OUT OF RANGE");
            break;
        case ERR_REDIMENSIONED_ARRAY:
            printf("REDIMENSIONED ARRAY");
            break;
        case ERR_DIVISION_BY_ZERO:
            printf("DIVISION BY ZERO");
            break;
        case ERR_ILLEGAL_DIRECT:
            printf("ILLEGAL DIRECT");
            break;
        case ERR_TYPE_MISMATCH:
            printf("TYPE MISMATCH");
            break;
        case ERR_OUT_OF_STRING_SPACE:
            printf("OUT OF STRING SPACE");
            break;
        case ERR_STRING_TOO_LONG:
            printf("STRING TOO LONG");
            break;
        case ERR_STRING_FORMULA_TOO_COMPLEX:
            printf("STRING FORMULA TOO COMPLEX");
            break;
        case ERR_CANT_CONTINUE:
            printf("CAN'T CONTINUE");
            break;
        case ERR_UNDEFINED_FUNCTION:
            printf("UNDEFINED FUNCTION");
            break;
        default:
            printf("ERROR");
            break;
    }
}

/* Stub implementations for remaining functions */
static ExprValue evaluate_expression(void) {
    ExprValue result;
    result.type = VAR_NUMERIC;
    result.value.num_val.exponent = 0;
    return result;
}

static Variable* find_variable(const char *name, VarType type) {
    for (int i = 0; i < basic.var_count; i++) {
        if (strcmp(basic.variables[i].name, name) == 0 &&
            basic.variables[i].type == type) {
            return &basic.variables[i];
        }
    }
    return NULL;
}

static Variable* create_variable(const char *name, VarType type) {
    if (basic.var_count >= MAX_VARS) {
        error(ERR_OUT_OF_MEMORY);
    }
    Variable *var = &basic.variables[basic.var_count++];
    strncpy(var->name, name, 2);
    var->type = type;
    memset(&var->value, 0, sizeof(var->value));
    return var;
}

static void stmt_input(void) { /* TODO */ }
static void stmt_goto(void) { /* TODO */ }
static void stmt_if(void) { /* TODO */ }
static void stmt_for(void) { /* TODO */ }
static void stmt_next(void) { /* TODO */ }
static void stmt_gosub(void) { /* TODO */ }
static void stmt_return(void) { /* TODO */ }
static void stmt_dim(void) { /* TODO */ }
static void stmt_read(void) { /* TODO */ }
static void stmt_data(void) { /* TODO */ }
static void stmt_restore(void) { /* TODO */ }
static void stmt_stop(void) { /* TODO */ }
static void stmt_end(void) { /* TODO */ }
static void stmt_rem(void) { 
    /* Skip to end of statement */
    while (*basic.txt_ptr != '\0' && *basic.txt_ptr != ':') {
        basic.txt_ptr++;
    }
}
static void stmt_poke(void) { /* TODO */ }
static void stmt_clear(void) { /* TODO */ }
static void stmt_list(void) { list_program(); }
static void stmt_new(void) { new_program(); }
static void stmt_run(void) { run_program(); }
static void stmt_cont(void) { /* TODO */ }

static char* tokenize_line(const char *input) {
    /* Simple tokenization - in real implementation would convert keywords to tokens */
    char *result = strdup(input);
    return result;
}

static void list_program(void) {
    ProgramLine *line = basic.program;
    while (line) {
        printf("%d %s\n", line->line_number, line->text);
        line = line->next;
    }
}

static void new_program(void) {
    /* Clear program */
    while (basic.program) {
        ProgramLine *next = basic.program->next;
        free(basic.program->text);
        free(basic.program);
        basic.program = next;
    }
    /* Clear variables */
    basic.var_count = 0;
    basic.array_count = 0;
    print_string("READY\n");
}

static void run_program(void) {
    if (!basic.program) {
        error(ERR_ILLEGAL_DIRECT);
    }
    basic.direct_mode = false;
    /* TODO: Execute program */
}

static void add_line(uint16_t line_num, const char *text) {
    /* TODO: Add program line */
}

static void delete_line(uint16_t line_num) {
    /* TODO: Delete program line */
}

static ProgramLine* find_line(uint16_t line_num) {
    ProgramLine *line = basic.program;
    while (line) {
        if (line->line_number == line_num) {
            return line;
        }
        line = line->next;
    }
    return NULL;
}

static Token get_token(void) {
    skip_spaces();
    /* TODO: Implement token recognition */
    return TOK_END;
}

static void skip_spaces(void) {
    while (*basic.txt_ptr == ' ') {
        basic.txt_ptr++;
    }
}

static bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

static bool is_alpha(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

static bool is_alnum(char c) {
    return is_digit(c) || is_alpha(c);
}

static char getch(void) {
    return getchar();
}

static void putch(char c) {
    putchar(c);
}

static void print_string(const char *s) {
    printf("%s", s);
}

static void print_number(Float n) {
    /* TODO: Implement floating point output */
    printf("0");
}

static char* input_line(void) {
    static char buffer[BUFLEN];
    if (fgets(buffer, BUFLEN, stdin) == NULL) {
        return NULL;
    }
    /* Remove newline */
    char *newline = strchr(buffer, '\n');
    if (newline) *newline = '\0';
    return buffer;
}

static void print_newline(void) {
    printf("\n");
    basic.term_pos = 0;
}

static Float int_to_float(int16_t val) {
    Float result;
    /* TODO: Implement integer to float conversion */
    memset(&result, 0, sizeof(Float));
    return result;
}

static int16_t float_to_int(Float val) {
    /* TODO: Implement float to integer conversion */
    return 0;
}
