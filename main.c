#include "store.h"

int main(void) {

    //create a space for sys to take all state of the store
    SystemState sys;
    sys_init(&sys);

    char line[MAX_LINE_LEN]; //buffer

    while (fgets(line, sizeof(line), stdin)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[len - 1] = '\0';
            len--;
        }
        if (len == 0) continue;

        char cmd[32];
        if (sscanf(line, "%s", cmd) != 1) continue; //a line with all space //sscanf: string scanf 

        if (strcmp(cmd, "IMPORT") == 0) {
            char filename[MAX_LINE_LEN];
            sscanf(line, "%*s %s", filename); //%*s: scanf and ignore
            
            int count = cmd_import(&sys, filename);
            if (count < 0) printf("ERR FILE_OPEN\n"); //file not open return -1
            else printf("OK IMPORT %d\n", count);
        } 
        else if (strcmp(cmd, "PRICE") == 0) {
            char pid[MAX_ID_LEN];
            int price;
            sscanf(line, "%*s %s %d", pid, &price);
            
            if (cmd_price(&sys, pid, price) != 0) printf("ERR NO_PRODUCT\n");
            else printf("OK PRICE %s %d\n", pid, price);
        } 
        else if (strcmp(cmd, "PROMO") == 0) {
            char a[MAX_ID_LEN], b[MAX_ID_LEN];
            int n, p;
            sscanf(line, "%*s %s %d %s %d", a, &n, b, &p);
            cmd_promo(&sys, a, n, b, p);
            printf("OK PROMO\n");
        } else if (strcmp(cmd, "CART") == 0) {
            char cid[MAX_ID_LEN];
            sscanf(line, "%*s %s", cid);
            cmd_cart(&sys, cid);
            printf("OK CART %s\n", cid);
        } else if (strcmp(cmd, "ADD") == 0) {
            char cid[MAX_ID_LEN], pid[MAX_ID_LEN];
            int qty, total_qty = 0;
            sscanf(line, "%*s %s %s %d", cid, pid, &qty);
            int res = cmd_add(&sys, cid, pid, qty, &total_qty);
            if (res == 1) {
                printf("ERR NO_CART\n");
            } else if (res == 2) {
                printf("ERR NO_PRODUCT\n");
            } else {
                printf("OK ADD %s %s %d\n", cid, pid, total_qty);
            }
        } else if (strcmp(cmd, "CHECKOUT") == 0) {
            char cid[MAX_ID_LEN];
            sscanf(line, "%*s %s", cid);
            cmd_checkout(&sys, cid);
        } else if (strcmp(cmd, "QUERY") == 0) {
            char pid[MAX_ID_LEN];
            sscanf(line, "%*s %s", pid);
            if (cmd_query(&sys, pid) != 0) {
                printf("ERR NO_PRODUCT\n");
            }
        } else if (strcmp(cmd, "REPORT") == 0) {
            cmd_report(&sys);
        } else if (strcmp(cmd, "SAVE") == 0) {
            char filename[MAX_LINE_LEN];
            sscanf(line, "%*s %s", filename);
            if (cmd_save(&sys, filename) != 0) {
                printf("ERR FILE_OPEN\n");
            } else {
                printf("OK SAVE\n");
            }
        } else if (strcmp(cmd, "LOAD") == 0) {
            char filename[MAX_LINE_LEN];
            sscanf(line, "%*s %s", filename);
            if (cmd_load(&sys, filename) != 0) {
                printf("ERR FILE_OPEN\n");
            } else {
                printf("OK LOAD\n");
            }
        } 
        // [NEW: Member Feature] create new member: MEMBER <mid> <name>
        else if (strcmp(cmd, "MEMBER") == 0) {
            char mid[MAX_ID_LEN];
            char name[MAX_NAME_LEN];
            int offset = 0;
            if (sscanf(line, "%*s %s %n", mid, &offset) == 1) { //MEMBER->%*s, M001->mid, Alice Wang\0->offset='A' idx
                strncpy(name, line + offset, MAX_NAME_LEN - 1);
                name[MAX_NAME_LEN - 1] = '\0';
                if (cmd_member_add(&sys, mid, name) != 0) {
                    printf("ERR DUP_MEMBER\n");
                } else {
                    printf("OK MEMBER %s\n", mid);
                }
            }
        }
        // [NEW: Member Feature] Link Cart to Member: MEMBER_CART <cid> <mid>
        else if (strcmp(cmd, "MEMBER_CART") == 0) {
            char cid[MAX_ID_LEN], mid[MAX_ID_LEN];
            sscanf(line, "%*s %s %s", cid, mid);
            int res = cmd_member_cart(&sys, cid, mid);
            if (res == 1) {
                printf("ERR NO_CART\n");
            } else if (res == 2) {
                printf("ERR NO_MEMBER\n");
            } else {
                printf("OK MEMBER_CART %s %s\n", cid, mid);
            }
        }
        // [NEW: Member Feature] Check points and add spending: MEMBER_QUERY <mid>
        else if (strcmp(cmd, "MEMBER_QUERY") == 0) {
            char mid[MAX_ID_LEN];
            sscanf(line, "%*s %s", mid);
            if (cmd_member_query(&sys, mid) != 0) {
                printf("ERR NO_MEMBER\n");
            }
        }
        else if (strcmp(cmd, "QUIT") == 0) {
            printf("BYE\n");
            break;
        }
    }

    sys_free_all(&sys);
    return 0;
}