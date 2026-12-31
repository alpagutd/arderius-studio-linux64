#ifndef ARD_DROPMENU_H
#define ARD_DROPMENU_H
#include "geometry.h"
#include <stddef.h>
typedef struct {const char *label;int command;} ArMenuItem;
typedef struct {const char *label;const ArMenuItem *items;size_t count;} ArMenuGroup;
typedef struct {const ArMenuGroup *groups;size_t count;int open,hover;} ArMenu;
typedef int (*ArMenuEnabled)(int);
void ar_menu_init(ArMenu *m,const ArMenuGroup *g,size_t n);
ArRect ar_menu_head(const ArMenu *m,size_t i);
ArRect ar_menu_panel(const ArMenu *m,int w);
ArRect ar_menu_row(const ArMenu *m,int w,size_t i);
int ar_menu_mouse(ArMenu *m,int w,int x,int y,int press,ArMenuEnabled enabled,int *cmd);
int ar_menu_key(ArMenu *m,unsigned scan,unsigned ch,ArMenuEnabled enabled,int *cmd);
#endif
