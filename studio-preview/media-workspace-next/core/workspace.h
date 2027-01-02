#ifndef ARD_WORKSPACE_H
#define ARD_WORKSPACE_H
/* Original shared workspace view state. No GUI backend or document state.
 * Dimensions are frontend-native units (terminal cells or X11 pixels).
 * A temporary focus mode never overwrites the user's panel visibility. */
enum { AR_WS_LEFT=1, AR_WS_RIGHT=2, AR_WS_BOTTOM=4 };
typedef struct {unsigned defaults,shown;int focus;int preferred[3];int initial[3];} ArWorkspace;
#define AR_WORKSPACE_INIT(mask,left,right,bottom) {mask,mask,0,{left,right,bottom},{left,right,bottom}}
static inline int ar_ws_index(unsigned pane){return pane==AR_WS_LEFT?0:pane==AR_WS_RIGHT?1:pane==AR_WS_BOTTOM?2:-1;}
static inline int ar_ws_visible(const ArWorkspace *w,unsigned pane){return !w->focus&&(w->shown&pane)!=0;}
static inline void ar_ws_show(ArWorkspace *w,unsigned pane){if(ar_ws_index(pane)>=0){w->shown|=pane;w->focus=0;}}
static inline void ar_ws_toggle(ArWorkspace *w,unsigned pane){
 if(ar_ws_index(pane)<0)return;
 if(w->focus){ar_ws_show(w,pane);return;}w->shown^=pane;
}
static inline void ar_ws_focus(ArWorkspace *w){w->focus=!w->focus;}
static inline void ar_ws_reset(ArWorkspace *w){w->focus=0;w->shown=w->defaults;for(int i=0;i<3;i++)w->preferred[i]=w->initial[i];}
static inline void ar_ws_resize(ArWorkspace *w,unsigned pane,int delta,int low,int high){
 int i=ar_ws_index(pane);if(i<0||low<0||high<low)return;
 long long n=(long long)w->preferred[i]+delta;if(n<low)n=low;if(n>high)n=high;w->preferred[i]=(int)n;
}
static inline int ar_ws_extent(const ArWorkspace *w,unsigned pane,int total,int canvas_min,int panel_min){
 int i=ar_ws_index(pane);if(i<0||total<0||canvas_min<0||panel_min<0||!ar_ws_visible(w,pane)||total<canvas_min)return 0;
 int available=total-canvas_min;if(available<panel_min)return 0;
 int want=w->preferred[i];if(want<panel_min)want=panel_min;return want>available?available:want;
}
/* Resize a dock without leaking geometry into the document. Keep the saved
 * preference so Esc can cancel a gesture even when the view was constrained. */
typedef struct {unsigned pane;int start,extent,saved;} ArWorkspaceResize;
static inline int ar_ws_drag_begin(ArWorkspaceResize *d,const ArWorkspace *w,unsigned pane,int point,int extent){
 int i=ar_ws_index(pane);if(i<0||extent<=0||!ar_ws_visible(w,pane))return 0;
 d->pane=pane;d->start=point;d->extent=extent;d->saved=w->preferred[i];return 1;
}
static inline int ar_ws_drag_update(const ArWorkspaceResize *d,ArWorkspace *w,int point,int low,int high){
 int i=ar_ws_index(d->pane);if(i<0||high<low)return 0;
 long long delta=(long long)point-d->start;long long want=d->extent+(d->pane==AR_WS_LEFT?delta:-delta);
 if(want<low)want=low;if(want>high)want=high;
 int changed=w->preferred[i]!=(int)want;w->preferred[i]=(int)want;return changed;
}
static inline void ar_ws_drag_end(ArWorkspaceResize *d,ArWorkspace *w,int cancel){
 int i=ar_ws_index(d->pane);if(i>=0&&cancel)w->preferred[i]=d->saved;d->pane=0;
}
/* Monotone map of design units into the larger dock and inverse hit mapping.
 * Rectangles map both endpoints, so adjacent controls have no gaps or overlap. */
static inline int ar_ws_map_axis(int n,int design,int actual){
 return design>0&&actual>=design?(int)((long long)n*actual/design):n;
}
static inline int ar_ws_unmap_axis(int n,int design,int actual){
 return design>0&&actual>=design&&n>=0?(int)((((long long)n+1)*design-1)/actual):n;
}
#endif
