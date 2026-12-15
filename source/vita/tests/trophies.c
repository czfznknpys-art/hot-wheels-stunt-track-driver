/* Run with a disposable directory containing an empty SAVES folder. */
#include "trophies.h"
#include <assert.h>
const char *root_path;
uint32_t canvas[640*480];
void text_at(const char *s,int x,int y,int size,uint32_t color){
    assert(s && x>=0 && x<640 && y>=0 && y<480 && size>0 && color);
}
int main(int argc,char **argv){
    assert(argc==2);root_path=argv[1];
    App a={.page=TITLE,.course=1,.mode=PRACTICE,.medal=1};
    load_book(&a);
    assert(!earned(book));
    assert(!earned(record_race(book,&a)));
    a.success=1;a.mode=CUSTOM;
    assert(!earned(record_race(book,&a)));
    a.mode=GRAND_PRIX;a.info[10]=1;
    store_book(record_race(book,&a));
    assert(earned(book)==3 && !trophy_error);
    for(int i=1;i<=6;i++){a.course=i;store_book(record_race(book,&a));}
    assert(earned(book)==11 && book.gold==63);
    a.available[5]=1;
    load_book(&a);
    assert(earned(book)==43 && !trophy_error);
    a.mode=PRACTICE;a.course=7;a.medal=2;a.info[10]=43;
    store_book(record_race(book,&a));
    assert(earned(book)==47 && book.gold==63);
    a.medal=1;store_book(record_race(book,&a));
    load_book(&a);assert(earned(book)==63 && book.gold==127);
    show_book(&a);shelf=1;show_book(&a);
    char path[512];assert(trophy_path(path,next_book^1));
    FILE *f=fopen(path,"wb");assert(f);fclose(f);
    load_book(&a);assert(earned(book)==47);
    store_book(record_race(book,&a));load_book(&a);assert(earned(book)==63);
    puts("PASS: all six trophies, Wire, gold, duplicates, reload and interrupted save");
}
