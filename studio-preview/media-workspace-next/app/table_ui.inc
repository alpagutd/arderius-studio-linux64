/* Direct cell focus is independent of the surrounding frame selection. Both
   this view and Sheet use the very same sparse worksheet and undo history. */
static Frame *focused_table(void){Frame *f=page_find(&model,table_focus);ArRect cell;return f&&f->id==selected&&f->page==current_page&&page_table_rect(f,row,col,&cell)?f:NULL;}
static void focus_table(Frame *f,uint32_t r,uint32_t c){ArRect cell;if(!page_table_rect(f,r,c,&cell))return;selected=table_focus=f->id;layer_view=0;row=r;col=c;inline_edit=0;link_from=0;message("Table cell selected. Type or F2 edit; Enter applies; Esc exits.");}
static void table_move(Frame *f,int dx,int dy,int wrap){
 ArTableGrid g;if(!page_table_grid(f,&g))return;
 uint32_t rmax=f->row+(uint32_t)g.rows-1,cmax=f->col+(uint32_t)g.cols-1;
 if(rmax>=SHEET_ROWS)rmax=SHEET_ROWS-1;if(cmax>=SHEET_COLS)cmax=SHEET_COLS-1;
 if(dx<0&&col>f->col)col--;else if(dx>0&&col<cmax)col++;
 else if(dx>0&&wrap&&row<rmax){col=f->col;row++;}
 else if(dx<0&&wrap&&row>f->row){col=cmax;row--;}
 if(dy<0&&row>f->row)row--;else if(dy>0&&row<rmax)row++;
}
static int table_key(unsigned long k){
 Frame *f=focused_table();if(!table_focus)return 0;
 if(!f){if(!commit())return 1;table_focus=0;return 0;}
 unsigned ch=(k>>8)&255,scan=(k>>16)&255,ctrl=(unsigned)_ksys1(66,3),shift=ctrl&3;ctrl&=12;
 if(scan==1){if(editing){editing=0;message("Cell edit cancelled.");}else{table_focus=0;message("Frame selected. Drag edge to move.");}return 1;}
 if(ctrl&&scan==31){action(4);return 1;}
 if(scan==65||scan==66||(ctrl&&(scan==44||scan==21))){if(commit())history_action(scan==66||scan==21);return 1;}
 if(scan==28||ch==13){if(editing){if(commit())table_move(f,0,1,0);}else begin(1);return 1;}
 if(scan==15||ch==9){if(commit())table_move(f,shift?-1:1,0,1);return 1;}
 if(scan==75||scan==77||scan==72||scan==80){if(commit())table_move(f,scan==75?-1:scan==77?1:0,scan==72?-1:scan==80?1:0,0);return 1;}
 if(scan==60){if(!editing)begin(1);return 1;}
 if(scan==83){if(editing){length=0;input[0]=0;}else if(change_cell(&model,&history,row,col,"")){dirty=1;message("Cell cleared.");}return 1;}
 if(scan==14||ch==8){if(editing&&length)input[--length]=0;return 1;}
 if(!ctrl&&ch>=32&&ch<=126){if(!editing&&!begin(0))return 1;if(reserve(length+2)){input[length++]=(char)ch;input[length]=0;}else message("Not enough memory.");return 1;}
 return 1; /* Do not interpret a letter or Delete as an object command. */
}
static void table_selection_draw(void){
 Frame *f=focused_table();ArRect r;if(!f||!page_table_rect(f,row,col,&r))return;
 ArRect q=ar_viewport_rect(&viewport,r),z;if(!ar_intersect(q,viewport.screen,&z))return;
 if(editing){rect(z.x+1,z.y+1,z.w-2,z.h-2,PAPER);if(z.w>=12&&z.h>=16){size_t cap=(size_t)(z.w-9)/8;size_t skip=length>cap?length-cap:0;txt(z.x+3,z.y+2,INK,input+skip,length-skip);int caret=z.x+3+(int)(length-skip)*8;if(caret>=z.x+z.w-2)caret=z.x+z.w-3;rect(caret,z.y+2,1,z.h-4,INK);}}
 rect(z.x,z.y,z.w,2,ACCENT);rect(z.x,z.y+z.h-2,z.w,2,ACCENT);rect(z.x,z.y,2,z.h,ACCENT);rect(z.x+z.w-2,z.y,2,z.h,ACCENT);
}
static void table_inspector(void){
 Frame *f=focused_table();if(!f)return;char b[64],cl[12];sheet_column(col,cl,sizeof cl);snprintf(b,sizeof b,"Cell %s%u",cl,row+1);label(IX+8,304,INK,b);
 rect(IX+8,324,195,24,editing?SELECT:PAPER);label(IX+13,328,ACCENT,"fx");const char *s=editing?input:sheet_input(&doc.sheet,row,col);size_t n=strlen(s),cap=20;cliptext(IX+37,328,INK,s+(n>cap&&editing?n-cap:0),cap);
}
