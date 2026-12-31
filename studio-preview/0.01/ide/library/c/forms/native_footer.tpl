{-1,0,0,0,0,0,"",""}
};
@EVENT_HANDLERS@
static void rad_dispatch(unsigned sender,int event_type,int value){
    (void)sender;(void)event_type;(void)value;
@EVENT_DISPATCH@}
int main(void){
    if(!ard_rad_open(@TITLE@,@WIDTH@,@HEIGHT@,@BG@,@ACCENT@,@BUTTON@,@TEXT@))return 1;
    for(unsigned i=0;widgets[i].kind>=0;i++){
        const RadWidget *w=&widgets[i];
        if(!ard_rad_add(w->kind,w->id,w->x,w->y,w->w,w->h,w->caption))return 1;
    }
    return ard_rad_loop(rad_dispatch)?0:1;
}
