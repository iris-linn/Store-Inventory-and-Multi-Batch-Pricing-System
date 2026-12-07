#define INVENTORY_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ID_LEN 16
#define MAX_NAME_LEN 32
#define MAX_LINE_LEN 256


//Linked List of batch 
typedef struct Batch {
    int batch_id;
    int qty;
    int unit_cost;
    struct Batch *next;
} Batch;

//Linked List of product
typedef struct Product {
    char pid[MAX_ID_LEN];
    char name[MAX_NAME_LEN];
    int price; //-1 means no value yet
    Batch *batch_head;
    Batch *batch_tail;
    struct Product *next;
} Product;

//Promote rule
typedef struct Promotion {
    int active;
    char pid_a[MAX_ID_LEN];
    int qty_a;
    char pid_b[MAX_ID_LEN];
    int percent_p;
} Promotion;

//Linked List of item in cart
typedef struct CartItem {
    char pid[MAX_ID_LEN];
    int qty;
    struct CartItem *next;
} CartItem;

//Linked List of cart
typedef struct Cart {
    char cid[MAX_ID_LEN];
    char mid[MAX_ID_LEN]; // [NEW: Member Feature] member id
    CartItem *items;
    struct Cart *next;
} Cart;

// [NEW: Member Feature] Linked List of Member
typedef struct Member {
    char mid[MAX_ID_LEN];
    char name[MAX_NAME_LEN];
    int points;            // bonus point
    long long total_spent; // history total spent
    struct Member *next;
} Member;

//System maintenance
typedef struct SystemState {
    int next_batch_id;
    Product *products; //ordered by accending ASCII for pid
    Promotion promo;
    Cart *carts;
    Member *members;   // [NEW: Member Feature] ordered by accending ASCII for mid
    long long revenue;
    long long cogs;
    long long gift_cost;
} SystemState;

//Function define
void sys_init(SystemState *sys);
void sys_free_all(SystemState *sys);
void sys_close_all_carts(SystemState *sys);

int cmd_import(SystemState *sys, const char *filename);
int cmd_price(SystemState *sys, const char *pid, int price);
int cmd_promo(SystemState *sys, const char *a, int n, const char *b, int p);
int cmd_cart(SystemState *sys, const char *cid);
int cmd_add(SystemState *sys, const char *cid, const char *pid, int qty, int *out_total_qty);
int cmd_checkout(SystemState *sys, const char *cid);
int cmd_query(SystemState *sys, const char *pid);
void cmd_report(SystemState *sys);
int cmd_save(SystemState *sys, const char *filename);
int cmd_load(SystemState *sys, const char *filename);

// [NEW: Member Feature] Member function define
int cmd_member_add(SystemState *sys, const char *mid, const char *name);
int cmd_member_cart(SystemState *sys, const char *cid, const char *mid);
int cmd_member_query(SystemState *sys, const char *mid);