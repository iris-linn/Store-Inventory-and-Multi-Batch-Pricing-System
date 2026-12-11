#include "store.h"

//get current total stock for product
static int get_product_stock(const Product *p) {
    int stock = 0;
    const Batch *b = p->batch_head;
    while (b != NULL) {
        stock += b->qty;
        b = b->next;
    }
    return stock;
}

//find product node by pid
static Product *find_product(SystemState *sys, const char *pid) {
    Product *cur = sys->products;
    while (cur != NULL) {
        if (strcmp(cur->pid, pid) == 0) return cur;
        cur = cur->next;
    }
    return NULL;
}

// [NEW: Member Feature] find member node by mid
static Member *find_member(SystemState *sys, const char *mid) {
    Member *cur = sys->members;
    while (cur != NULL) {
        if (strcmp(cur->mid, mid) == 0) return cur;
        cur = cur->next;
    }
    return NULL;
}

//get or create product by pid ASCII order
static Product *get_or_create_product(SystemState *sys, const char *pid, const char *name) {
    Product *cur = sys->products;
    Product *prev = NULL;

    while (cur != NULL && strcmp(cur->pid, pid) < 0) { //before what we need
        prev = cur;
        cur = cur->next;
    }

    if (cur != NULL && strcmp(cur->pid, pid) == 0) {
        return cur;
    }

    Product *new_p = (Product *)malloc(sizeof(Product));
    strncpy(new_p->pid, pid, MAX_ID_LEN - 1);
    new_p->pid[MAX_ID_LEN - 1] = '\0';
    strncpy(new_p->name, name, MAX_NAME_LEN - 1);
    new_p->name[MAX_NAME_LEN - 1] = '\0';
    new_p->price = -1;
    new_p->batch_head = NULL;
    new_p->batch_tail = NULL;

    new_p->next = cur;
    if (prev == NULL) { //the first one
        sys->products = new_p;
    } else {
        prev->next = new_p;
    }
    return new_p;
}

//add beatch to the last
static void add_batch(Product *p, int batch_id, int qty, int unit_cost) {
    Batch *b = (Batch *)malloc(sizeof(Batch));
    b->batch_id = batch_id;
    b->qty = qty;
    b->unit_cost = unit_cost;
    b->next = NULL;

    if (p->batch_tail == NULL) {
        p->batch_head = b;
    } else {
        p->batch_tail->next = b;
    }
    p->batch_tail = b;
}

//free batches of product
static void free_batches(Product *p) {
    Batch *b = p->batch_head;
    while (b != NULL) {
        Batch *nxt = b->next;
        free(b);
        b = nxt;
    }
    p->batch_head = NULL;
    p->batch_tail = NULL;
}

//find cart
static Cart *find_cart(SystemState *sys, const char *cid) {
    Cart *c = sys->carts;
    while (c != NULL) {
        if (strcmp(c->cid, cid) == 0) return c;
        c = c->next;
    }
    return NULL;
}

//close and free specific cart
static void close_cart(SystemState *sys, const char *cid) {
    Cart *curr = sys->carts;
    Cart *prev = NULL;
    while (curr != NULL) {
        if (strcmp(curr->cid, cid) == 0) {
            if (prev == NULL) {
                sys->carts = curr->next;
            } else {
                prev->next = curr->next;
            }
            CartItem *item = curr->items;
            while (item != NULL) {
                CartItem *next_item = item->next;
                free(item);
                item = next_item;
            }
            free(curr);
            return;
        }
        prev = curr;
        curr = curr->next;
    }
}

//initialize system state
void sys_init(SystemState *sys) {
    sys->next_batch_id = 1;
    sys->products = NULL;
    sys->promo.active = 0;
    sys->carts = NULL;
    sys->members = NULL; // [NEW: Member Feature] initialize member list
    sys->revenue = 0;
    sys->cogs = 0;
    sys->gift_cost = 0;
}

//close and free all carts
void sys_close_all_carts(SystemState *sys) {
    Cart *curr = sys->carts;
    while (curr != NULL) {
        Cart *next_cart = curr->next;
        CartItem *item = curr->items;
        while (item != NULL) {
            CartItem *next_item = item->next;
            free(item);
            item = next_item;
        }
        free(curr);
        curr = next_cart;
    }
    sys->carts = NULL;
}

//free everything
void sys_free_all(SystemState *sys) {
    sys_close_all_carts(sys);
    Product *p = sys->products;
    while (p != NULL) {
        Product *next_p = p->next;
        free_batches(p);
        free(p);
        p = next_p;
    }
    sys->products = NULL;

    // [NEW: Member Feature] free member list
    Member *m = sys->members;
    while (m != NULL) {
        Member *next_m = m->next;
        free(m);
        m = next_m;
    }
    sys->members = NULL;
}

//take one oldest product for gift and return the cost 
static int take_one_gift_unit(Product *p) {
    Batch *head = p->batch_head;
    if (head == NULL) return 0;
    int cost = head->unit_cost;
    head->qty -= 1;
    if (head->qty == 0) {
        p->batch_head = head->next;
        if (p->batch_head == NULL) p->batch_tail = NULL;
        free(head);
    }
    return cost;
}

//deduct qty of product by batch FIFO order and add total cost
static int deduct_fifo_stock(Product *p, int qty) {
    int total_cost = 0;
    while (qty > 0 && p->batch_head != NULL) {
        Batch *head = p->batch_head;
        if (head->qty <= qty) {
            total_cost += head->qty * head->unit_cost;
            qty -= head->qty;
            p->batch_head = head->next;
            if (p->batch_head == NULL) p->batch_tail = NULL;
            free(head);
        } else {
            total_cost += qty * head->unit_cost;
            head->qty -= qty;
            qty = 0;
        }
    }
    return total_cost;
}

//1. IMPORT
int cmd_import(SystemState *sys, const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (!fp) return -1;

    char line[MAX_LINE_LEN];
    int batches_imported = 0;

    while (fgets(line, sizeof(line), fp)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[len - 1] = '\0';
            len--;
        }
        if (len == 0) continue;

        char *p_hash = strstr(line, "###");
        char *p_at = strstr(line, "@@@");
        char *p_and = strstr(line, "&&&");
        if (!p_hash || !p_at || !p_and) continue;

        *p_hash = '\0';
        *p_at = '\0';
        *p_and = '\0';
        //test data: P001\0##Coffee Beans\0@@2\0&&100\0
        
        char *pid = line; //P001
        char *name = p_hash + 3; //Coffee Beans
        int qty = atoi(p_at + 3); //2 atoi: string to int
        int unit_cost = atoi(p_and + 3); //100

        Product *p = get_or_create_product(sys, pid, name); //are there P001 before? 
        add_batch(p, sys->next_batch_id++, qty, unit_cost);
        batches_imported++;
    }

    fclose(fp);
    return batches_imported;
}

//2. PRICE
int cmd_price(SystemState *sys, const char *pid, int price) {
    Product *p = find_product(sys, pid);
    if (!p) return -1;
    p->price = price;
    return 0;
}

//3. PROMO
int cmd_promo(SystemState *sys, const char *a, int n, const char *b, int p) {
    sys->promo.active = 1;
    strncpy(sys->promo.pid_a, a, MAX_ID_LEN - 1);
    sys->promo.pid_a[MAX_ID_LEN - 1] = '\0';
    sys->promo.qty_a = n;
    strncpy(sys->promo.pid_b, b, MAX_ID_LEN - 1);
    sys->promo.pid_b[MAX_ID_LEN - 1] = '\0';
    sys->promo.percent_p = p;
    return 0;
}

//4. CART
int cmd_cart(SystemState *sys, const char *cid) {
    Cart *new_c = (Cart *)malloc(sizeof(Cart));
    strncpy(new_c->cid, cid, MAX_ID_LEN - 1);
    new_c->cid[MAX_ID_LEN - 1] = '\0';
    new_c->mid[0] = '\0'; // [NEW: Member Feature] default no linked member
    new_c->items = NULL;
    new_c->next = sys->carts;
    sys->carts = new_c;
    return 0;
}

//5. ADD
int cmd_add(SystemState *sys, const char *cid, const char *pid, int qty, int *out_total_qty) {
    Cart *c = find_cart(sys, cid);
    if (!c) return 1; // ERR NO_CART 

    Product *p = find_product(sys, pid);
    if (!p) return 2; // ERR NO_PRODUCT 

    CartItem *curr = c->items;
    CartItem *prev = NULL;
    while (curr != NULL && strcmp(curr->pid, pid) < 0) {
        prev = curr;
        curr = curr->next;
    }

    if (curr != NULL && strcmp(curr->pid, pid) == 0) {
        curr->qty += qty;
        *out_total_qty = curr->qty;
    } else {
        CartItem *new_item = (CartItem *)malloc(sizeof(CartItem));
        strncpy(new_item->pid, pid, MAX_ID_LEN - 1);
        new_item->pid[MAX_ID_LEN - 1] = '\0';
        new_item->qty = qty;
        new_item->next = curr;
        if (prev == NULL) {
            c->items = new_item;
        } else {
            prev->next = new_item;
        }
        *out_total_qty = qty;
    }
    return 0;
}

//6. CHECKOUT
int cmd_checkout(SystemState *sys, const char *cid) {
    Cart *c = find_cart(sys, cid);
    if (!c) {
        printf("ERR NO_CART\n");
        return 0;
    }

    //check price and stock by ASCII order
    CartItem *it = c->items;
    while (it != NULL) {
        Product *p = find_product(sys, it->pid);
        if (p == NULL || p->price < 0) {
            printf("ERR NO_PRICE\n");
            close_cart(sys, cid);
            return 0;
        }
        if (get_product_stock(p) < it->qty) {
            printf("ERR INSUFFICIENT %s\n", it->pid);
            close_cart(sys, cid);
            return 0;
        }
        it = it->next;
    }

    //promo or not?
    int promo_applies = 0;
    if (sys->promo.active) {
        it = c->items;
        while (it != NULL) {
            if (strcmp(it->pid, sys->promo.pid_a) == 0 && it->qty >= sys->promo.qty_a) {
                promo_applies = 1;
                break;
            }
            it = it->next;
        }
    }

    //calculate subtotal and output receipt items 
    printf("RECEIPT %s\n", cid);
    int total_receipt = 0;
    it = c->items;
    while (it != NULL) {
        Product *p = find_product(sys, it->pid);
        int discount_p = 100;
        int is_discounted = 0;
        if (promo_applies && strcmp(it->pid, sys->promo.pid_b) == 0) {
            discount_p = sys->promo.percent_p;
            is_discounted = 1;
        }
        int subtotal = (p->price * it->qty * discount_p + 50) / 100; //rounds to the nearest dollar
        total_receipt += subtotal;

        if (is_discounted) {
            printf("  %s x%d @%d *%d%% = %d\n", it->pid, it->qty, p->price, discount_p, subtotal);
        } else {
            printf("  %s x%d @%d = %d\n", it->pid, it->qty, p->price, subtotal);
        }
        it = it->next;
    }
    printf("TOTAL %d\n", total_receipt);

    //deduct stock by FIFO order and calculate cost
    int cost_total = 0; 
    it = c->items;
    while (it != NULL) {
        Product *p = find_product(sys, it->pid);
        cost_total += deduct_fifo_stock(p, it->qty);
        it = it->next;
    }
    printf("COST %d\n", cost_total);

    //calculate gift: 1 every $1000 
    int gift_quota = total_receipt / 1000;
    int gifts_given = 0;
    int this_gift_cost = 0;

    for (int g = 0; g < gift_quota; g++) {
        Product *best_prod = NULL;
        int best_diff = 0;

        Product *p = sys->products;
        while (p != NULL) {
            if (p->price >= 0 && p->batch_head != NULL && p->batch_head->qty > 0) {
                int diff = p->price - p->batch_head->unit_cost;
                if (best_prod == NULL || diff < best_diff ||
                    (diff == best_diff && strcmp(p->pid, best_prod->pid) < 0)) {
                    best_prod = p;
                    best_diff = diff;
                }
            }
            p = p->next;
        }

        if (best_prod != NULL) {
            int unit_c = take_one_gift_unit(best_prod);
            this_gift_cost += unit_c;
            gifts_given++;
            printf("GIFT %s @%d\n", best_prod->pid, unit_c);
        } else {
            break;
        }
    }

    if (gifts_given == 0 && gift_quota == 0) {
        printf("GIFT none\n");
    } else if (gifts_given == 0 && gift_quota > 0) {
        printf("GIFT none\n");
        printf("GIFT_SHORT %d\n", gift_quota);
    } else if (gifts_given < gift_quota) {
        printf("GIFT_SHORT %d\n", gift_quota - gifts_given);
    }

    //calculate and add profit
    int profit = total_receipt - cost_total - this_gift_cost;
    printf("PROFIT %d\n", profit);

    // [NEW: Member Feature] if cart link to member, add points as total/10 and new member data
    if (c->mid[0] != '\0') {
        Member *m = find_member(sys, c->mid);
        if (m != NULL) {
            int earned_points = total_receipt / 10;
            m->points += earned_points;
            m->total_spent += total_receipt;
            printf("POINTS %s +%d total=%d\n", m->mid, earned_points, m->points);
        }
    }

    sys->revenue += total_receipt;
    sys->cogs += cost_total;
    sys->gift_cost += this_gift_cost;

    close_cart(sys, cid);
    return 0;
}

//7. QUERY
int cmd_query(SystemState *sys, const char *pid) {
    Product *p = find_product(sys, pid);
    if (!p) return -1;

    int stock = get_product_stock(p);
    if (p->price < 0) {
        printf("QUERY %s %s price=none stock=%d\n", p->pid, p->name, stock);
    } else {
        printf("QUERY %s %s price=%d stock=%d\n", p->pid, p->name, p->price, stock);
    }

    Batch *b = p->batch_head;
    while (b != NULL) {
        printf("  #%d qty=%d cost=%d\n", b->batch_id, b->qty, b->unit_cost);
        b = b->next;
    }
    return 0;
}

//8. REPORT
void cmd_report(SystemState *sys) {
    printf("REPORT\n");
    Product *p = sys->products;
    while (p != NULL) {
        int stock = get_product_stock(p);
        if (stock > 0) {
            int value = 0;
            Batch *b = p->batch_head;
            while (b != NULL) {
                value += b->qty * b->unit_cost;
                b = b->next;
            }
            printf("  %s stock=%d value=%d\n", p->pid, stock, value);
        }
        p = p->next;
    }
    printf("REVENUE %lld\n", sys->revenue);
    printf("COGS %lld\n", sys->cogs);
    printf("GIFTCOST %lld\n", sys->gift_cost);
    printf("PROFIT %lld\n", sys->revenue - sys->cogs - sys->gift_cost);
}

//9. SAVE
int cmd_save(SystemState *sys, const char *filename) {
    FILE *fp = fopen(filename, "w");
    if (!fp) return -1;

    // (1) NEXT_BATCH
    fprintf(fp, "NEXT_BATCH %d\n", sys->next_batch_id);

    // (2) PRODUCTS
    int prod_count = 0;
    Product *p = sys->products;
    while (p != NULL) {
        prod_count++;
        p = p->next;
    }
    fprintf(fp, "PRODUCTS %d\n", prod_count);
    p = sys->products;
    while (p != NULL) {
        fprintf(fp, "%s %d\n", p->pid, p->price);
        fprintf(fp, "%s\n", p->name);
        p = p->next;
    }

    // (3) PROMO 
    if (sys->promo.active) {
        fprintf(fp, "PROMO 1\n");
        fprintf(fp, "%s %d %s %d\n", sys->promo.pid_a, sys->promo.qty_a, sys->promo.pid_b, sys->promo.percent_p);
    } else {
        fprintf(fp, "PROMO 0\n");
    }

    // (4) TOTALS
    fprintf(fp, "TOTALS %lld %lld %lld\n", sys->revenue, sys->cogs, sys->gift_cost);

    // (5) BATCHES
    int total_batches = 0;
    p = sys->products;
    while (p != NULL) {
        Batch *b = p->batch_head;
        while (b != NULL) {
            if (b->qty > 0) total_batches++;
            b = b->next;
        }
        p = p->next;
    }
    fprintf(fp, "BATCHES %d\n", total_batches);
    p = sys->products;
    while (p != NULL) {
        Batch *b = p->batch_head;
        while (b != NULL) {
            if (b->qty > 0) {
                fprintf(fp, "%s %d %d %d\n", p->pid, b->batch_id, b->qty, b->unit_cost);
            }
            b = b->next;
        }
        p = p->next;
    }

    // [NEW: Member Feature] (6) MEMBERS: fprintf member data by accending mid, name in its own line with spaces
    int member_count = 0;
    Member *m = sys->members;
    while (m != NULL) {
        member_count++;
        m = m->next;
    }
    if(member_count) fprintf(fp, "MEMBERS %d\n", member_count);
    m = sys->members;
    while (m != NULL) {
        fprintf(fp, "%s %d %lld\n", m->mid, m->points, m->total_spent);
        fprintf(fp, "%s\n", m->name);
        m = m->next;
    }

    fclose(fp);
    return 0;
}

//10. LOAD
int cmd_load(SystemState *sys, const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (!fp) return -1;

    sys_free_all(sys);
    sys_init(sys);

    char line[MAX_LINE_LEN];

    // (1) NEXT_BATCH
    if (fgets(line, sizeof(line), fp)) {
        sscanf(line, "NEXT_BATCH %d", &sys->next_batch_id);
    }

    // (2) PRODUCTS
    if (fgets(line, sizeof(line), fp)) {
        int prod_count = 0;
        sscanf(line, "PRODUCTS %d", &prod_count);
        for (int i = 0; i < prod_count; i++) {
            char pid[MAX_ID_LEN];
            int price = -1;
            char name[MAX_NAME_LEN];

            if (!fgets(line, sizeof(line), fp)) break;
            sscanf(line, "%s %d", pid, &price);

            if (!fgets(name, sizeof(name), fp)) break;
            size_t nlen = strlen(name);
            while (nlen > 0 && (name[nlen - 1] == '\n' || name[nlen - 1] == '\r')) {
                name[nlen - 1] = '\0';
                nlen--;
            }

            Product *p = get_or_create_product(sys, pid, name);
            p->price = price;
        }
    }

    // (3) PROMO
    if (fgets(line, sizeof(line), fp)) {
        int promo_count = 0;
        sscanf(line, "PROMO %d", &promo_count);
        if (promo_count == 1) {
            if (fgets(line, sizeof(line), fp)) {
                sscanf(line, "%s %d %s %d", sys->promo.pid_a, &sys->promo.qty_a, sys->promo.pid_b, &sys->promo.percent_p);
                sys->promo.active = 1;
            }
        }
    }

    // (4) TOTALS
    if (fgets(line, sizeof(line), fp)) {
        sscanf(line, "TOTALS %lld %lld %lld", &sys->revenue, &sys->cogs, &sys->gift_cost);
    }

    // (5) BATCHES
    if (fgets(line, sizeof(line), fp)) {
        int batch_count = 0;
        sscanf(line, "BATCHES %d", &batch_count);
        for (int i = 0; i < batch_count; i++) {
            char pid[MAX_ID_LEN];
            int b_id = 0, qty = 0, cost = 0;
            if (!fgets(line, sizeof(line), fp)) break;
            sscanf(line, "%s %d %d %d", pid, &b_id, &qty, &cost);
            Product *p = find_product(sys, pid);
            if (p != NULL) {
                add_batch(p, b_id, qty, cost);
            }
        }
    }

    // [NEW: Member Feature] (6) MEMBERS: if no data saved then fgets skip it
    if (fgets(line, sizeof(line), fp)) {
        int member_count = 0;
        if (sscanf(line, "MEMBERS %d", &member_count) == 1) {
            for (int i = 0; i < member_count; i++) {
                char mid[MAX_ID_LEN];
                int points = 0;
                long long spent = 0;
                char name[MAX_NAME_LEN];

                if (!fgets(line, sizeof(line), fp)) break;
                sscanf(line, "%s %d %lld", mid, &points, &spent);

                if (!fgets(name, sizeof(name), fp)) break;
                size_t nlen = strlen(name);
                while (nlen > 0 && (name[nlen - 1] == '\n' || name[nlen - 1] == '\r')) {
                    name[nlen - 1] = '\0';
                    nlen--;
                }

                cmd_member_add(sys, mid, name);
                Member *m = find_member(sys, mid);
                if (m != NULL) {
                    m->points = points;
                    m->total_spent = spent;
                }
            }
        }
    }

    fclose(fp);
    return 0;
}

// [NEW: Member Feature] 11. MEMBER: insert new member by mid ASCII order
int cmd_member_add(SystemState *sys, const char *mid, const char *name) {
    Member *cur = sys->members;
    Member *prev = NULL;

    while (cur != NULL && strcmp(cur->mid, mid) < 0) {
        prev = cur;
        cur = cur->next;
    }

    // if mid exist return error
    if (cur != NULL && strcmp(cur->mid, mid) == 0) {
        return -1;
    }

    Member *new_m = (Member *)malloc(sizeof(Member));
    strncpy(new_m->mid, mid, MAX_ID_LEN - 1);
    new_m->mid[MAX_ID_LEN - 1] = '\0';
    strncpy(new_m->name, name, MAX_NAME_LEN - 1);
    new_m->name[MAX_NAME_LEN - 1] = '\0';
    new_m->points = 0;
    new_m->total_spent = 0;

    new_m->next = cur;
    if (prev == NULL) {
        sys->members = new_m;
    } else {
        prev->next = new_m;
    }
    return 0;
}

// [NEW: Member Feature] 12. MEMBER_CART: link cart to member
int cmd_member_cart(SystemState *sys, const char *cid, const char *mid) {
    Cart *c = find_cart(sys, cid);
    if (!c) return 1; // ERR NO_CART 

    Member *m = find_member(sys, mid);
    if (!m) return 2; // ERR NO_MEMBER 

    strncpy(c->mid, mid, MAX_ID_LEN - 1);
    c->mid[MAX_ID_LEN - 1] = '\0';
    return 0;
}

// [NEW: Member Feature] 13. MEMBER_QUERY: query member data and points
int cmd_member_query(SystemState *sys, const char *mid) {
    Member *m = find_member(sys, mid);
    if (!m) return -1;

    printf("MEMBER %s %s points=%d spent=%lld\n", m->mid, m->name, m->points, m->total_spent);
    return 0;
}
