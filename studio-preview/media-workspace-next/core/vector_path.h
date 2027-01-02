#ifndef ARD_VECTOR_PATH_H
#define ARD_VECTOR_PATH_H
#include "geometry.h"
#include <stddef.h>
#include <stdint.h>
/* Device independent normalized coordinates (0..10000). A path is immutable
 * after construction; frame transforms do not modify its source segments. */
enum { AR_PATH_SCALE=10000, AR_PATH_MAX=128, AR_PATH_EDGE_MAX=8192, AR_PATH_WIDTH_MAX=40, AR_PEN_MAX=AR_PATH_MAX-2 };
typedef enum { AR_PATH_MOVE=1,AR_PATH_LINE,AR_PATH_CUBIC,AR_PATH_CLOSE } ArPathOp;
typedef enum { AR_PATH_STROKE=1,AR_PATH_FILL=2 } ArPathStyle;
typedef enum { AR_NODE_CORNER=0,AR_NODE_SMOOTH,AR_NODE_SYMMETRIC } ArNodeKind;
typedef struct {uint16_t op,x1,y1,x2,y2,x,y,node;} ArPathSegment;
typedef struct {ArPathSegment *items;size_t count;unsigned style,width;} ArPath;
typedef struct {double x,y;} ArPathPoint;
typedef struct {ArPathPoint a,b;} ArPathEdge;
typedef struct {ArPathEdge *items;size_t count,capacity;} ArPathLines;
/* Zero width is the legacy 2-unit stroke; width is independent of zoom and
 * object resizing. Filled paths have width zero. */
unsigned ar_path_width(const ArPath *);
int ar_path_equal(const ArPath *,const ArPath *);
void ar_path_free(ArPath *);
int ar_path_valid(const ArPath *);
int ar_path_clone(ArPath *,const ArPath *);
/* "stroke [width] M 0 0 L 10000 10000" or "fill M ... C ... Z".
 * A failed parse/clone leaves the previous output unchanged. */
int ar_path_parse(ArPath *,const char *);
int ar_path_format(const ArPath *,char *,size_t);
ArPathPoint ar_path_point(ArTransform,unsigned x,unsigned y);
/* Point roles: 0 endpoint, 1 first cubic control, 2 second cubic control. */
typedef struct {size_t segment;unsigned role;} ArPathHandle;
int ar_path_handle(const ArPath *,ArPathHandle,uint16_t *,uint16_t *);
int ar_path_move_handle(ArPath *,ArPathHandle,unsigned,unsigned);
/* Canonical anchor indices: the repeated end of an explicit closed cubic
 * shares the MOVE anchor. SIZE_MAX denotes a non-anchor. */
size_t ar_path_anchor(const ArPath *,size_t);
typedef struct {unsigned char chosen[AR_PATH_MAX];} ArNodeSelection;
int ar_path_node_toggle(const ArPath *,ArNodeSelection *,size_t);
size_t ar_path_node_count(const ArNodeSelection *);
int ar_path_move_nodes(ArPath *,const ArNodeSelection *,int dx,int dy);
int ar_path_set_node_kind(ArPath *,size_t,ArNodeKind);
int ar_path_split_after(const ArPath *,size_t,ArPath *,size_t *);
int ar_path_delete_node(const ArPath *,size_t,ArPath *);
int ar_path_unpoint(ArTransform,double,double,uint16_t *,uint16_t *);
/* A pen is transient; the page receives only a successfully built path.
 * hx/hy are the outgoing tangent handle in page units, equal to x/y for a corner. */
typedef struct {int x,y,hx,hy;} ArPenNode;
typedef struct {ArPenNode nodes[AR_PEN_MAX];size_t count;} ArPen;
int ar_pen_push(ArPen *,ArPenNode,int,int);
int ar_pen_build(const ArPen *,int,int,int,int,unsigned,ArRect *,ArPath *);
int ar_pen_parse(ArPen *,int *,unsigned *,const char *,int,int);
int ar_path_bounds(const ArPath *,ArTransform,ArRect *);
void ar_path_lines_free(ArPathLines *);
int ar_path_flatten(const ArPath *,ArTransform,double tolerance,ArPathLines *);
/* Bounded polygon Boolean over flattened closed fill paths. The result is
 * editable line contours (even-odd), not a fitted cubic approximation.
 * Empty, ambiguous or over-budget results leave output untouched. */
typedef enum { AR_BOOL_UNION,AR_BOOL_INTERSECT,AR_BOOL_DIFFERENCE,AR_BOOL_XOR,AR_BOOL_COUNT } ArBoolean;
int ar_path_boolean(const ArPath *,ArTransform,const ArPath *,ArTransform,ArBoolean,int pw,int ph,int minbox,ArRect *,ArPath *);
int ar_path_hit(const ArPath *,ArTransform,int x,int y);
/* Clip-aware portable fill (even-odd) / variable-width round stroke preview. */
typedef void (*ArPathSpan)(void *,ArRect,unsigned);
/* Explicit opaque paint; flags==0 denotes the legacy frame color/style.
 * Cap/join values match PDF and Cairo. Miter limit is fixed at 4. */
enum { AR_PAINT_FILL=1,AR_PAINT_STROKE=2 };
typedef enum { AR_DASH_SOLID,AR_DASH_DASH,AR_DASH_DOT } ArDash;
typedef enum { AR_CAP_BUTT,AR_CAP_ROUND,AR_CAP_SQUARE } ArCap;
typedef enum { AR_JOIN_MITER,AR_JOIN_ROUND,AR_JOIN_BEVEL } ArJoin;
typedef struct {uint32_t flags,fill,stroke,width,dash,cap,join;} ArPaint;
int ar_paint_valid(ArPaint);
int ar_paint_parse(ArPaint *,const char *);
int ar_paint_format(ArPaint,char *,size_t);
int ar_path_closed(const ArPath *);
void ar_shape_path(int ellipse,ArPathSegment items[6],ArPath *);
int ar_path_paint_valid(const ArPath *,ArPaint);
int ar_path_paint_bounds(const ArPath *,ArTransform,ArPaint,ArRect *);
int ar_path_paint_raster(const ArPath *,ArTransform,ArPaint,ArRect,ArPathSpan,void *);
int ar_path_paint_hit(const ArPath *,ArTransform,ArPaint,int,int);
int ar_paint_dashes(ArPaint,double pattern[2]);
int ar_path_raster(const ArPath *,ArTransform,ArRect,unsigned,ArPathSpan,void *);
#endif
