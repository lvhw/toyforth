#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <assert.h>

#define TFOBJ_TYPE_INT 0
#define TFOBJ_TYPE_STR 1
#define TFOBJ_TYPE_BOOL 2
#define TFOBJ_TYPE_LIST 3
#define TFOBJ_TYPE_SYMBOL 4

typedef struct tfobj {
    int refcount;
    int type;   // TFOBJ_TYPE_*
    union {
        int i;
        struct {
            char *ptr;
            size_t len;
        } str;
        struct {
            struct tfobj **ele;
            size_t len;
            size_t alloc_len;
        } list;
    };
} tfobj;

typedef struct tfparser {
    char *prg;  // The program to compile into a list.
    char *p;    // Next token to parse.
} tfparser;

/* function table. */
typedef struct tfctx tfctx;
typedef void (*callback_t)(tfctx *ctx, tfobj *name);

typedef struct {
    tfobj *name;
    callback_t func;
    tfobj *user_func;
} FunctionTableEntry;

typedef struct FunctionTable {
    FunctionTableEntry *entries;
    size_t func_count;
} FunctionTable;

void tf_add(tfctx *ctx, tfobj *name) {
    ;
}
void tf_sub(tfctx *ctx, tfobj *name) {
    ;
}

typedef struct tfctx {
    tfobj *stack;
    struct FunctionTable  *functions;
} tfctx;


/* ============== Allocation wrappers ===================== */
void *xmalloc(size_t size) {
    void *ptr = malloc(size);
    if (ptr == NULL) {
        fprintf(stderr, "Out of memory allocating %zu bytes\n", size);
        exit(1);
    }
    return ptr;
}

void *xcalloc(size_t nmeb, size_t size) {
    void *ptr = calloc(nmeb, size);
    if (ptr == NULL) {
        fprintf(stderr, "Out of memory allocating %zu bytes", size);
        exit(1);
    }
    return ptr;
}

void *xrealloc(void *ptr, size_t size) {
    void *new_ptr = realloc(ptr, size);
    if (new_ptr == NULL) {
        fprintf(stderr, "Out of memory allocating %zu bytes", size);
        exit(1);
    }
    return new_ptr;
}
/* ============== Object related functions ================ 
*
* 
* Allocate and initialize a new Toy Forth object. */ 
tfobj *createObject(int type) {
    tfobj *o = xmalloc(sizeof(tfobj));
    o->type = type;
    o->refcount = 1;
    return o;
}



tfobj *createIntObject(int i) {
    tfobj *o = createObject(TFOBJ_TYPE_INT);
    o->i = i;
    return o;
}

tfobj *createBoolObject(int i) {
    tfobj *o = createObject(TFOBJ_TYPE_BOOL);
    o->i = i;
    return o;
}
/* ====================== String function ============*/
tfobj *createStringObject(char *s, size_t len) {
    tfobj *o = createObject(TFOBJ_TYPE_STR);
    o->str.len = len;
    o->str.ptr = xmalloc(len + 1);
    memcpy(o->str.ptr, s, len);
    o->str.ptr[len] = '\0';
    return o;
}

tfobj *createSymbolObject(char *s, size_t len) {
    tfobj *o = createStringObject(s, len);
    o->type = TFOBJ_TYPE_SYMBOL;
    return o;
}

/* Compare the */
int compareStringObject(tfobj *a, tfobj *b) {
    assert(a->type == TFOBJ_TYPE_STR || a->type == TFOBJ_TYPE_SYMBOL);
    assert(b->type == TFOBJ_TYPE_STR || b->type == TFOBJ_TYPE_SYMBOL);
    size_t min_len = a->str.len < b->str.len ? a->str.len : b->str.len;
    int cmp = memcmp(a->str.ptr, b->str.ptr, min_len);
    if (cmp == 0) {
        if (a->str.len == b->str.len) return 0;
        else if (a->str.len > b->str.len) return 1;
        else return -1;
    } else {
        if (cmp < 0) return -1;
        else return 1;
    }
}
/* ==================== List functioin ===============*/
tfobj *createListObject(void) {
    tfobj *o = createObject(TFOBJ_TYPE_LIST);
    o->list.len = 0;
    o->list.ele = NULL;
    o->list.alloc_len = 0;
    return o;
}
void retain(tfobj *o) {
    o->refcount++;
}
void freeObject(tfobj *o);
void release(tfobj *o) {
    assert(o->refcount > 0);
    o->refcount--;
    if (o->refcount == 0) freeObject(o);
}

/* Add new element at the end of the list.
 * Increments the reference count of the added element. */
void listPush(tfobj *l, tfobj *ele) {
    retain(ele);
    if (l->list.len == l->list.alloc_len) {
        size_t new_cap = l->list.alloc_len ? (l->list.alloc_len * 2) : 4;
        l->list.ele = xrealloc(l->list.ele, sizeof(tfobj*) * new_cap);
        l->list.alloc_len = new_cap;
    }
    l->list.ele[l->list.len] = ele;
    l->list.len++;
}


/* ================== Turn program into toy forth list ==== */
void parseSpaces(tfparser *parser) {
    while(isspace(parser->p[0])) parser->p++;
}
#define MAX_NUM_LEN 32
tfobj *parseNumbers(tfparser *parser) {
    if (parser == NULL) {
        return NULL;
    }
    char buf[MAX_NUM_LEN];
    char *start = parser->p;
    char *end;
    if (parser->p[0] == '-') parser->p++;
    while(parser->p[0] && isdigit(parser->p[0])) {
        parser->p++; 
    }
    end = parser->p;
    int numlen = end - start;
    if (numlen >= MAX_NUM_LEN) return NULL;
    memcpy(buf, start, numlen);
    buf[numlen] = 0;

    tfobj *o = createIntObject(atoi(buf));
    return o;
}
int is_symbol_char(int c) {
    char symbols[] = "+-*/%";
    if (isalpha(c))
        return 1;
    else if (strchr(symbols, c) != NULL)
        return 1;
    else 
        return 0;
}
tfobj *parseSymbol(tfparser *parser) {
    char *start = parser->p;
    while(parser->p[0] && is_symbol_char(parser->p[0])) parser->p++;
    int len = parser->p - start;
    tfobj *s = createSymbolObject(start, len);
    return s;

}
tfobj *compile(char *prg) {
    tfparser parser;
    parser.prg = prg;
    parser.p = prg;
    tfobj *parsed = createListObject();
    while(*parser.p) {
        tfobj *o;
        char *start_token = parser.p;
        parseSpaces(&parser);
        if (parser.p[0] == 0) break;
        if (isdigit(parser.p[0]) ||((parser.p[0] == '-') && isdigit(parser.p[1]))) {
            o = parseNumbers(&parser);
        } else if(is_symbol_char(parser.p[0])) {
            o = parseSymbol(&parser);
        } else {
            o = NULL;
        }

        if (o == NULL) {
            release(parsed);
            printf("Syntax error near: %32s\n",start_token); 
            return NULL;
        } else {
            listPush(parsed, o);
        }
    }
    return parsed; 
}

void  print_object(tfobj* prg) {
    switch(prg->type) {
    case TFOBJ_TYPE_INT:
        printf("%d", prg->i);
        break;
    case TFOBJ_TYPE_LIST:
        printf("[");
        for (size_t j = 0; j < prg->list.len; j++) {
            tfobj *o = prg->list.ele[j];
            print_object(o);
            if (j != prg->list.len - 1)
                printf(" ");
        }
        printf("]");
        break;
    case TFOBJ_TYPE_SYMBOL:
        printf("%s",prg->str.ptr);
        break;
    case TFOBJ_TYPE_STR:
        printf("%s", prg->str.ptr);
        break;
    default:
        printf("?");
        break;
    }
}

void freeObject(tfobj *o) {
    if (!o) return;
    switch (o->type) {
        case TFOBJ_TYPE_STR:
        case TFOBJ_TYPE_SYMBOL:
            free(o->str.ptr);
            break;
        case TFOBJ_TYPE_LIST:
            for (size_t i = 0; i < o->list.len; i++) {
                tfobj *ele = o->list.ele[i];
                release(ele);
            }
            free(o->list.ele);
            break;
        default:
            break;
    }
    free(o);
}
/* ======================= exec and context=========================== */

FunctionTableEntry *getFunctionByName(tfctx *ctx, tfobj *word) {
    for (size_t i = 0; i < ctx->functions->func_count; i++) {
        FunctionTableEntry *fe = &ctx->functions->entries[i];
        if (compareStringObject(fe->name, word) == 0)
            return fe;
    }
    return NULL;
}


void registerCFunction(tfctx *ctx, char *name,
                        callback_t callback)
{
    FunctionTableEntry *fe;
    tfobj *oname = createStringObject(name, strlen(name));
    fe = getFunctionByName(ctx, oname);
    if (fe) {
        if (fe->user_func) {
            release(fe->user_func);
            fe->user_func = NULL;
        }
        fe->func = callback;
    } else {
        fe = registFunction(ctx, oname);
        fe->func = callback;
    }
    release(oname);
}

tfctx *createContext(void) {
    tfctx *ctx = xmalloc(sizeof(*ctx));
    ctx->stack = createListObject();
    ctx->functions = xmalloc(sizeof(*ctx->functions));
    ctx->functions->entries = NULL;
    ctx->functions->func_count = 0;
    registerCFunction(ctx, "+", basicMathFunctions);
    return ctx;
}


/* try to resolve and call the function associated with the 
symbol name 'word'. return 0 if the symbol was actuall bound to 
some function, return 1 otherwise.*/
int callSymbol(tfctx *ctx, tfobj *word) {
    FunctionTableEntry *fe = getFunctionByName(ctx, word);
    if (fe == NULL) return 1;
    fe->func(ctx,word);
    return 0;
}

/* Execute the toy forth program stored in the list 'prg'.*/
void exec(tfctx *ctx, tfobj *prg) {
    assert(prg->type == TFOBJ_TYPE_LIST);
    for (size_t j = 0; j < prg->list.len; j++) {
        tfobj *word = prg->list.ele[j];
        switch (word->type) {
        case TFOBJ_TYPE_SYMBOL:
            callSymbol(ctx, word);
            break;
        default:
            listPush(ctx->stack, word);
            break;
        }
    }
}



/* ======================= Main =========================== */

int main(int argc, char **argv) {
     if (argc != 2) {
        fprintf(stderr, "Usage: %s <filename>\n", argv[0]);
        return 1;
    }
    FILE *fp = fopen(argv[1], "r");
    if (fp == NULL) {
        perror("Opening toy forth program");
        return 1;
    }
    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    printf("the file size is %ld\n", file_size);
    fseek(fp, 0, SEEK_SET);
    char *prgtext = xmalloc(file_size + 1);
    fread(prgtext,1, file_size, fp);
    prgtext[file_size] = 0;
    printf("%s\n", prgtext);
    tfobj *prg = compile(prgtext);
    if (prg) {
        print_object(prg);
        printf("\n");
        //freeObject(prg);
    }
    tfctx *ctx = createContext();
    exec(ctx, prg);
    print_object(ctx->stack);
    free(prgtext);
    fclose(fp);
    return 0;
}
