// Terminal wireframe of the shared logical page. Print layout is rendered
// separately by the canonical PDF pipeline; terminal cells are not pixels.
class DtpView : public TView {
    struct Box {int x,y,w,h;};
    Box canvas{};
    bool guides=true,arranging=false,nodeMode=false,nodeChosen=false,paintMode=false;
    ArPathHandle handle{};
    bool snapping=false;
    unsigned snapTargets=AR_SNAP_ALL;
    ArSnapResult snapFeedback{};
    void snapMove(const ArDtpSelection &a,int &dx,int &dy){
        snapFeedback.axes=0;
        if(snapping&&snapTargets&&ar_dtp_snap_translation(&doc.doc,&a,dx,dy,snapTargets,10,6,&snapFeedback)){
            dx=snapFeedback.dx;dy=snapFeedback.dy;
        }
    }
    uint32_t nodeObject=0;
    ArNodeSelection nodeSelection{};
    Frame *nodeFrame(){Frame *f=ar_dtp_selected(&doc);if(f&&f->kind==F_PATH)return f;return nullptr;}
    void nodeReset(){nodeChosen=false;nodeSelection=ArNodeSelection{};}
    void nodeSync(){
        Frame *f=nodeFrame();if(!f||nodeObject!=f->id){nodeReset();nodeObject=f?f->id:0;}
    }
    void nodeSelect(Frame *f,ArPathHandle h){
        nodeReset();handle=h;nodeChosen=true;
        if(!h.role){handle.segment=ar_path_anchor(&f->path,h.segment);ar_path_node_toggle(&f->path,&nodeSelection,handle.segment);}
    }
    void nodeCycle(bool keep=false){
        nodeSync();Frame *f=nodeFrame();if(!f)return;
        size_t total=f->path.count*3,start=nodeChosen?handle.segment*3+handle.role+1:0;
        for(size_t i=0;i<total;i++){size_t k=(start+i)%total;ArPathHandle n{k/3,static_cast<unsigned>(k%3)};uint16_t a,b;
            if((n.role||ar_path_anchor(&f->path,n.segment)==n.segment)&&ar_path_handle(&f->path,n,&a,&b)){if(keep){handle=n;nodeChosen=true;}else nodeSelect(f,n);break;}}
    }
    void nodeNudge(int dx,int dy){
        nodeSync();Frame *f=nodeFrame();if(!f)return;if(!nodeChosen&&!ar_path_node_count(&nodeSelection))nodeCycle();
        auto clamp=[](int v){return static_cast<unsigned>(std::max(0,std::min(static_cast<int>(AR_PATH_SCALE),v)));};
        uint16_t a,b;bool ok=false;
        if(!handle.role&&ar_path_node_count(&nodeSelection))ok=change_path_nodes(&doc.doc,&doc.history,f->id,&nodeSelection,dx,dy);
        else if(nodeChosen&&ar_path_handle(&f->path,handle,&a,&b))ok=ar_dtp_node(&doc,handle,clamp(a+dx),clamp(b+dy));
        if(ok){doc.dirty=1;status="Node updated | Ctrl-Z Undo";}else status="Node movement rejected";
    }
    void nodeAll(bool all){
        nodeSync();nodeReset();Frame *f=nodeFrame();if(!all||!f)return;
        for(size_t i=0;i<f->path.count;i++)if(ar_path_anchor(&f->path,i)==i){nodeSelection.chosen[i]=1;if(!nodeChosen){handle={i,0};nodeChosen=true;}}
    }
    void nodeEdit(int op){
        nodeSync();Frame *f=nodeFrame();if(!f){status="Select an editable path first";return;}
        if(op==5||op==6){nodeAll(op==5);return;}
        if(op<=2){
            if(change_path_node_kind(&doc.doc,&doc.history,f->id,&nodeSelection,static_cast<ArNodeKind>(op))){doc.dirty=1;status=op==0?"Corner nodes":op==1?"Smooth nodes":"Symmetric nodes";}
            else status="Node mode rejected | choose anchors with two spans inside frame";return;
        }
        if(ar_path_node_count(&nodeSelection)!=1){status="Select exactly one anchor for Split/Delete";return;}
        size_t i=0,next=SIZE_MAX;while(!nodeSelection.chosen[i])i++;
        if(change_path_topology(&doc.doc,&doc.history,f->id,i,op==3,&next)){
            doc.dirty=1;nodeReset();if(next!=SIZE_MAX)nodeSelect(f,ArPathHandle{next,0});status=op==3?"Segment split | one Undo":"Node deleted | one Undo";
        }else status="Node edit rejected | minimum contour, endpoint, seam or path limit";
    }

    Frame *paintFrame(){Frame *f=ar_dtp_selected(&doc);return f&&ar_vector_kind(f->kind)?f:nullptr;}
    void paintEdit(int op){
        Frame *f=paintFrame();if(!f){status="Select a vector object";return;}ArPaint p=page_frame_paint(f);
        if(op==0||op==1){p.flags^=op==0?AR_PAINT_FILL:AR_PAINT_STROKE;if(!p.flags){status="Keep at least one paint enabled";return;}}
        else if(op==2&&p.width>1)p.width--;
        else if(op==3&&p.width<AR_PATH_WIDTH_MAX)p.width++;
        else if(op==4)p.dash=(p.dash+1)%3;
        else if(op==5)p.cap=(p.cap+1)%3;
        else if(op==6)p.join=(p.join+1)%3;
        else if(op==7)p=ArPaint{};
        if(change_paint(&doc.doc,&doc.history,f->id,p)){doc.dirty=1;status="Paint updated | one Undo";}
        else status="Paint rejected | open paths require a stroke";
    }
    ArDtpSelection &arrangement;
    void syncArrange(){if(arrangement.page!=doc.dtp_page)ar_dtp_selection_reset(&arrangement,doc.dtp_page);ar_dtp_selection_prune(&doc.doc,&arrangement);}
    void groupEdit(bool ungroup){
        syncArrange();if(!arrangement.count&&doc.dtp_selected)toggleCandidate(doc.dtp_selected);
        auto r=ungroup?ar_dtp_ungroup(&doc.doc,&doc.history,&arrangement):ar_dtp_group(&doc.doc,&doc.history,&arrangement);
        if(r==AR_DTP_CHANGED){doc.dirty=1;ar_dtp_select(&doc,arrangement.count==1?arrangement.ids[0]:0);arranging=true;ar_ws_show(&workspace,AR_WS_RIGHT);status=ungroup?"Group released | one Undo":"Group created | one Undo";}
        else status="Select adjacent siblings in one layer";
    }
    void enterGroup(bool leave){
        syncArrange();bool ok=leave?ar_dtp_selection_leave(&doc.doc,&arrangement):ar_dtp_selection_enter(&doc.doc,&arrangement,doc.dtp_selected);
        if(ok){ar_dtp_select(&doc,arrangement.count==1?arrangement.ids[0]:0);status=leave?"Parent scope":"Inside group | Esc returns";}
    }
    void transformSelected(int dx,int dy,double scale=1.,int angle=0){
        syncArrange();ArDtpSelection a=arrangement;if(!a.count&&doc.dtp_selected)ar_dtp_selection_toggle(&doc.doc,&a,doc.dtp_selected);
        auto r=ar_dtp_transform_selection(&doc.doc,&doc.history,&a,dx,dy,scale,angle);
        if(r==AR_DTP_CHANGED){doc.dirty=1;status="Selection transformed | one Undo";}else status="Unchanged or outside page";
    }
    std::vector<uint32_t> objectRows(){
        std::vector<uint32_t> ids;for(size_t l=0;l<page_layers_count(&doc.doc);l++)for(size_t i=0;i<doc.doc.count;i++){
            auto &f=doc.doc.frames[i];if(f.page!=doc.dtp_page||f.layer!=page_layer_at(&doc.doc,l)->id)continue;
            uint32_t id=page_frame_in_scope(&doc.doc,&f,arrangement.scope);if(id&&std::find(ids.begin(),ids.end(),id)==ids.end())ids.push_back(id);
        }return ids;
    }
    std::string objectLabel(uint32_t id){
        const ArGroup *g=page_group(&doc.doc,id);if(g)return "#"+std::to_string(id)+" L"+std::to_string(g->layer)+" Group >";
        Frame *f=page_find(&doc.doc,id);return f?label(*f):"";
    }
    bool arrangeActive()const{return arranging&&sidebar>0;}
    void toggleCandidate(uint32_t id){syncArrange();if(id&&!ar_dtp_selection_toggle(&doc.doc,&arrangement,id))status="Protected object or selection full";}
    void applyArrange(ArArrangeMode op){
        syncArrange();ArDtpArrangePlan *plan=nullptr;auto r=ar_dtp_arrange_prepare(&doc.doc,&arrangement,op,&plan);
        size_t moved=ar_dtp_arrange_changes(plan,nullptr,0);
        if(r==AR_DTP_CHANGED)r=ar_dtp_arrange_commit(&doc.doc,&doc.history,plan);
        if(r==AR_DTP_CHANGED){doc.dirty=1;status="Objects arranged | "+std::to_string(moved)+" moved | one Undo";}
        else status=r==AR_DTP_UNCHANGED?"Objects already arranged":"Selection or geometry rejected";
    }
    int sidebar=0;
    ArWorkspace &workspace;
    void geometry(){
        sidebar=ar_ws_extent(&workspace,AR_WS_RIGHT,size.x,58,26);
        int aw=std::max(1,size.x-sidebar-5),ah=std::max(1,size.y-6);
        int w=std::max(1,std::min(aw,ah*page_canvas_width(&doc.doc)*2/page_canvas_height(&doc.doc)));
        int h=std::max(1,std::min(ah,w*page_canvas_height(&doc.doc)/(page_canvas_width(&doc.doc)*2)));
        canvas={4+(aw-w)/2,3,w,h};
    }
    Box projection(ArTransform t) const{
        ArRect r=ar_bounds(t),clip{};
        if(!ar_intersect(r,ArRect{0,0,page_canvas_width(&doc.doc),page_canvas_height(&doc.doc)},&clip))return {0,0,0,0};
        int a=clip.x*canvas.w/page_canvas_width(&doc.doc),b=clip.y*canvas.h/page_canvas_height(&doc.doc);
        int z=(clip.x+clip.w)*canvas.w/page_canvas_width(&doc.doc),q=(clip.y+clip.h)*canvas.h/page_canvas_height(&doc.doc);
        return {canvas.x+a,canvas.y+b,std::max(1,z-a),std::max(1,q-b)};
    }
    static void flow(void *ctx,unsigned row,const char *s,size_t len){
        auto &out=*static_cast<std::vector<std::string> *>(ctx);
        if(row==out.size())out.push_back(clean(s,len));
    }
    void line(int y,const std::string &s,TColorAttr a){
        if(y<0||y>=size.y||size.x<=0)return;
        TDrawBuffer b;b.moveChar(0,' ',a,size.x);b.moveStr(0,tv(s),a,size.x);writeLine(0,y,size.x,1,b);
    }
    std::string label(const Frame &f) const {return "#"+std::to_string(f.id)+" L"+std::to_string(f.layer)+" "+ar_dtp_kind(f.kind)+(page_frame_editable(&doc.doc,&f)?"":" *");}
    std::string addr(uint32_t r,uint32_t c) const {char b[16];sheet_column(c,b,sizeof b);return std::string(b)+std::to_string(r+1);}
    struct Item {Frame *f;Box box;std::vector<std::string> rows;};
    struct PathCells {std::vector<std::string> *rows;int w,h,pw,ph;char mark;};
    static void pathCell(void *ctx,ArRect r,unsigned){auto &c=*static_cast<PathCells *>(ctx);int y=r.y*c.h/c.ph,a=r.x*c.w/c.pw,z=(r.x+r.w-1)*c.w/c.pw;for(int x=a;x<=z;x++)if(y>=0&&y<c.h&&x>=0&&x<c.w)(*c.rows)[y][x]=c.mark;}
    std::vector<Item> items(){
        std::vector<Item> out;
        for(size_t l=0;l<page_layers_count(&doc.doc);l++)for(size_t i=0;i<doc.doc.count;i++){
            Frame *f=&doc.doc.frames[i];if(f->page!=doc.dtp_page||f->layer!=page_layer_at(&doc.doc,l)->id||!page_frame_visible(&doc.doc,f,0))continue;
            Item item{f,projection(f->transform),{}};
            if(f->kind==F_PATH||f->paint.flags){
                item.box=canvas;item.rows.assign(canvas.h,std::string(canvas.w,' '));
                PathCells c{&item.rows,canvas.w,canvas.h,page_canvas_width(&doc.doc),page_canvas_height(&doc.doc),'#'};
                if(f->paint.flags){ArPathSegment seg[6];ArPath path{};
                    if(page_frame_path(f,seg,&path)){ArPaint p=f->paint;
                        if(p.flags&AR_PAINT_FILL){ArPaint q=p;q.flags=AR_PAINT_FILL;c.mark='.';ar_path_paint_raster(&path,f->transform,q,ArRect{0,0,c.pw,c.ph},pathCell,&c);}
                        if(p.flags&AR_PAINT_STROKE){ArPaint q=p;q.flags=AR_PAINT_STROKE;c.mark='#';ar_path_paint_raster(&path,f->transform,q,ArRect{0,0,c.pw,c.ph},pathCell,&c);}
                    }
                }else ar_path_raster(&f->path,f->transform,ArRect{0,0,c.pw,c.ph},f->color,pathCell,&c);
            }else if(f->kind==F_TEXT){
                int over=0;page_flow(&doc.doc,f,flow,&item.rows,&over);
                if(over)item.rows.push_back("[Overflow]");
                if(f->next)item.rows.push_back("-> #"+std::to_string(f->next));
            }else if(f->kind==F_TABLE){
                ArTableGrid g;if(page_table_grid(f,&g))for(int r=0;r<g.rows;r++){
                    std::string row;for(int c=0;c<g.cols;c++){uint32_t sr=f->row+r,sc=f->col+c;if(sr>=SHEET_ROWS||sc>=SHEET_COLS)continue;
                        char val[96];sheet_format(&doc.doc.data.sheet,sr,sc,val,sizeof val);
                        if(!row.empty())row+=" | ";
                        row+=safe(val);
                    }item.rows.push_back(row);
                }
            }else if(f->kind==F_CHART){
                item.rows.push_back("Data: "+addr(f->row,f->col));
                for(unsigned i=0;i<6&&f->row+i<SHEET_ROWS;i++){char val[96];sheet_format(&doc.doc.data.sheet,f->row+i,f->col,val,sizeof val);item.rows.push_back(safe(val));}
            }else if(f->kind==F_IMAGE)item.rows.push_back(std::to_string(f->image.w)+"x"+std::to_string(f->image.h)+" raster");
            else if(f->kind==F_RECT||f->kind==F_ELLIPSE){char color[16];std::snprintf(color,sizeof color,"#%06X",f->color);item.rows.push_back(color);}
            out.push_back(std::move(item));
        }return out;
    }
    std::string details() const{
        Frame *f=ar_dtp_selected(&doc);
        if(!f&&page_group(&doc.doc,doc.dtp_selected))return "Group #"+std::to_string(doc.dtp_selected)+" | Enter: children | arrows: move";
        if(!f)return doc.doc.mode==AR_MODE_VECTOR?"Tab selects objects | Layout menu inserts shapes":"Tab selects objects | DTP menu inserts frames";
        auto r=f->transform.rect;
        return label(*f)+" | X "+std::to_string(r.x)+" Y "+std::to_string(r.y)+" W "+std::to_string(r.w)+" H "+std::to_string(r.h)+" | "+std::to_string(f->transform.angle)+" deg"+(f->kind==F_PATH?(f->path.style==AR_PATH_STROKE?" | Stroke "+std::to_string(ar_path_width(&f->path)):" | Fill"):"");
    }
public:
    ArOfficeSession &doc;
    std::string status="Ready";
    DtpView(const TRect &r,ArOfficeSession &d,ArWorkspace &w):TView(r),arrangement(d.dtp_selection),workspace(w),doc(d){options|=ofSelectable;growMode=gfGrowHiX|gfGrowHiY;eventMask|=evMouseDown;hideCursor();}
    void groupCommand(bool ungroup){groupEdit(ungroup);drawView();}
    void toggleSnap(){snapping=!snapping;snapFeedback.axes=0;status=snapping?"Smart Snapping ON | drag objects":"Smart Snapping OFF";drawView();}
    void toggleSnapSource(unsigned source){
        snapTargets^=source;snapFeedback.axes=0;
        status=std::string(source==AR_SNAP_OBJECTS?"Object snapping":source==AR_SNAP_PAGE?"Page snapping":"Grid snapping")+(snapTargets&source?" ON":" OFF");
        drawView();
    }
    void booleanCommand(ArBoolean op){
        syncArrange();auto r=ar_dtp_boolean(&doc.doc,&doc.history,&arrangement,op);
        if(r==AR_DTP_CHANGED){
            doc.dirty=1;nodeMode=nodeChosen=paintMode=false;arranging=true;
            ar_ws_show(&workspace,AR_WS_RIGHT);ar_dtp_select(&doc,arrangement.ids[0]);
            status="Boolean result | one Undo";
        }else status="Boolean rejected | select two filled shapes in one layer; nonempty result required";
        drawView();
    }
    void toggleGuides(){guides=!guides;drawView();}
    void togglePaint(){paintMode=!paintMode;nodeMode=false;nodeReset();arranging=false;arrangement.count=0;if(paintMode){ar_ws_show(&workspace,AR_WS_RIGHT);status="Fill & Stroke | F/S +/- D C J R";}else status="Object palette";drawView();}
    void activatePaint(){if(!paintMode)togglePaint();else drawView();}
    bool nodesActive()const{return nodeMode;}
    void resetNodeSelection(){nodeReset();}
    void nodeCommand(int op){if(!nodeMode){paintMode=false;nodeMode=true;arranging=false;arrangement.count=0;ar_ws_show(&workspace,AR_WS_RIGHT);nodeReset();nodeCycle();}nodeEdit(op);drawView();}
    void toggleNodes(){
        paintMode=false;nodeMode=!nodeMode;nodeReset();arranging=false;arrangement.count=0;
        if(nodeMode){ar_ws_show(&workspace,AR_WS_RIGHT);nodeCycle();status="Node Tool | Tab cycles, arrows nudge, Esc exits";}else status="Object palette";drawView();
    }
    void toggleArrange(){
        nodeMode=nodeChosen=paintMode=false;arranging=!arranging;syncArrange();
        if(arranging){ar_ws_show(&workspace,AR_WS_RIGHT);if(!arrangement.count&&doc.dtp_selected)toggleCandidate(doc.dtp_selected);geometry();status=sidebar?"Arrange palette | Tab, Space, A/N, 1-9":"Enlarge terminal to 84 columns";}
        else status="Object palette";
        drawView();
    }
    void draw() override{
        hideCursor();if(size.x<28||size.y<10){line(0,"Enlarge terminal",bar);return;}
        geometry();syncArrange();if(nodeMode)nodeSync();auto all=items();auto objects=objectRows();
        line(0,std::string(doc.doc.mode==AR_MODE_VECTOR?"Arderius Office | Vector Drawing | ":"Arderius Office | DTP | ")+(doc.path[0]?safe(doc.path):"Untitled")+(doc.dirty?" *":""),bar);
        line(1,(doc.doc.mode==AR_MODE_VECTOR?std::string("Artboard"):"Page "+std::to_string(doc.dtp_page+1)+"/"+std::to_string(doc.doc.page_count))+" | "+std::string(page_paper_name(doc.doc.layout.paper))+(doc.doc.layout.dtp_portrait?" P":" L")+" | F8 Paper"+(doc.doc.mode==AR_MODE_VECTOR?" | Layout: add shapes | File: SVG":" | F4 Story"),bar);
        size_t first=0;int rows=std::max(1,arrangeActive()?size.y-12:canvas.h-1);
        if(sidebar&&objects.size()>static_cast<size_t>(rows))for(size_t i=0;i<objects.size();i++)if(objects[i]==doc.dtp_selected){if(i>=static_cast<size_t>(rows))first=i-(rows-1);break;}
        for(int y=2;y<size.y-2;y++){
            TDrawBuffer b;b.moveChar(0,' ',bar,size.x);
            if(y==2&&guides){
                for(int tick=0;tick<page_canvas_width(&doc.doc);tick+=80){
                    int x=canvas.x+tick*canvas.w/page_canvas_width(&doc.doc);
                    std::string n=std::to_string(tick);
                    if(x+static_cast<int>(n.size())<=canvas.x+canvas.w)b.moveStr(x,tv(n),bar,n.size());
                }
            }
            if(y>=canvas.y&&y<canvas.y+canvas.h){
                b.moveChar(canvas.x,guides?'.':' ',paper,canvas.w);
                if(guides){char num[8];std::snprintf(num,sizeof num,"%3d",(y-canvas.y)*page_canvas_height(&doc.doc)/canvas.h);b.moveStr(0,TStringView(num,3),bar,3);}
                for(auto &item:all){
                    const Box r=item.box;Frame &f=*item.f;
                    if(!r.w||!r.h||y<r.y||y>=r.y+r.h)continue;
                    bool selected=(arrangeActive()?ar_dtp_selection_frame(&doc.doc,&arrangement,&f):page_frame_in_scope(&doc.doc,&f,arrangement.scope)==doc.dtp_selected)&&page_frame_editable(&doc.doc,&f);
                    TColorAttr a=selected?selection:paper;const int n=y-r.y;
                    if(f.kind==F_PATH||f.paint.flags){for(int x=0;x<r.w;x++)if(item.rows[n][x]!=' ')b.moveChar(r.x+x,item.rows[n][x],a,1);continue;}
                    b.moveChar(r.x,(n==0||n==r.h-1)?'-':' ',a,r.w);
                    b.moveChar(r.x,(n==0||n==r.h-1)?'+':'|',a,1);
                    if(r.w>1)b.moveChar(r.x+r.w-1,(n==0||n==r.h-1)?'+':'|',a,1);
                    if(r.w>2){
                        if(n==0)b.moveStr(r.x+1,tv(label(f)),a,r.w-2);
                        else if(n<r.h-1&&static_cast<size_t>(n-1)<item.rows.size())
                            b.moveStr(r.x+1,tv(item.rows[n-1]),a,r.w-2);
                    }
                }
            }
            if(snapFeedback.axes&&y>=canvas.y&&y<canvas.y+canvas.h){
                int gx=canvas.x+std::min(canvas.w-1,std::max(0,snapFeedback.x*canvas.w/page_canvas_width(&doc.doc)));
                int gy=canvas.y+std::min(canvas.h-1,std::max(0,snapFeedback.y*canvas.h/page_canvas_height(&doc.doc)));
                if((snapFeedback.axes&AR_SNAP_Y)&&y==gy)b.moveChar(canvas.x,'-',selection,canvas.w);
                if(snapFeedback.axes&AR_SNAP_X)b.moveChar(gx,'|',selection,1);
            }
            if(nodeMode&&y>=canvas.y&&y<canvas.y+canvas.h){Frame *f=nodeFrame();if(f){
                for(unsigned role=0;role<3;role++)for(size_t i=0;i<f->path.count;i++){uint16_t a,z;ArPathHandle h{i,role};if((!role&&ar_path_anchor(&f->path,i)!=i)||!ar_path_handle(&f->path,h,&a,&z))continue;
                    ArPathPoint p=ar_path_point(f->transform,a,z);
                    int x=canvas.x+static_cast<int>(p.x*canvas.w/page_canvas_width(&doc.doc)),r=canvas.y+static_cast<int>(p.y*canvas.h/page_canvas_height(&doc.doc));
                    if(r!=y||x<canvas.x||x>=canvas.x+canvas.w)continue;
                    bool current=nodeChosen&&nodeObject==f->id&&handle.segment==i&&handle.role==role;
                    bool marked=!role&&nodeSelection.chosen[i];b.moveChar(x,current?'@':marked?'*':role?'+':f->path.items[i].node==AR_NODE_SYMMETRIC?'Y':f->path.items[i].node==AR_NODE_SMOOTH?'s':'o',(current||marked)?selection:paper,1);
                }
            }}
            if(sidebar){
                int x=size.x-sidebar;size_t idx=first+static_cast<size_t>(std::max(0,y-3));
                if(y==2){std::string h=paintMode?"Fill & Stroke":nodeMode?"Node Tool":arrangement.scope?"Inside group #"+std::to_string(arrangement.scope):arrangeActive()?(doc.doc.group_count?"Arrange / Groups":"Arrange / select objects"):"Objects / back to front";b.moveStr(x,tv(h),bar,sidebar);}
                else if(paintMode){
                    std::string a;Frame *f=paintFrame();
                    if(f){ArPaint p=page_frame_paint(f);char bfr[40];
                        const char *dash[]={"Solid","Dash","Dot"},*cap[]={"Butt","Round","Square"},*join[]={"Miter","Round","Bevel"};
                        if(y==3){std::snprintf(bfr,sizeof bfr,"F Fill %s #%06X",p.flags&1?"ON":"OFF",p.fill);a=bfr;}
                        else if(y==4){std::snprintf(bfr,sizeof bfr,"S Stroke %s #%06X",p.flags&2?"ON":"OFF",p.stroke);a=bfr;}
                        else if(y==5)a="Width "+std::to_string(p.width)+"   - / +";
                        else if(y==6)a=std::string("D Dash: ")+dash[p.dash];
                        else if(y==7)a=std::string("C Cap: ")+cap[p.cap];
                        else if(y==8)a=std::string("J Join: ")+join[p.join];
                        else if(y==9)a="R Reset legacy";
                        else if(y==10)a="Path > Paint Values...";
                    }else if(y==3)a="Select vector object";
                    b.moveStr(x,tv(a),bar,sidebar);
                }else if(nodeMode){
                    std::string a;
                    if(y==3)a="Selected: "+std::to_string(ar_path_node_count(&nodeSelection));
                    else if(y==4)a="Tab / Shift-Tab / Space";
                    else if(y==5)a="A All | N Clear";
                    else if(y==6)a="C Corner  S Smooth";
                    else if(y==7)a="Y Symmetric";
                    else if(y==8)a="I Split | Del Delete";
                    else if(y==9)a="Arrows move | Esc exits";
                    b.moveStr(x,tv(a),bar,sidebar);
                }else if(arrangeActive()&&y>=size.y-9){
                    std::string a=y==size.y-9?std::string("M Snap ")+(snapping?"ON ":"OFF")+" | B Union":y==size.y-8?"I Intersect D Sub X XOR":y==size.y-7?"Selected: "+std::to_string(arrangement.count):y==size.y-6?"1 Left 2 H-Ctr 3 Right":y==size.y-5?"4 Top 5 V-Ctr 6 Bottom":y==size.y-4?"7 Dist-X 8 Dist-Y 9 Snap":"A All N None S Similar G/U";
                    b.moveStr(x,tv(a),bar,sidebar);
                }else if(idx<objects.size()){
                    uint32_t id=objects[idx];auto text=objectLabel(id);
                    if(arrangeActive())text=std::string(ar_dtp_selection_contains(&arrangement,id)?"[x] ":"[ ] ")+text;
                    b.moveChar(x,' ',id==doc.dtp_selected?selection:bar,sidebar);
                    b.moveStr(x,tv(text),id==doc.dtp_selected?selection:bar,sidebar);
                }
            }
            writeLine(0,y,size.x,1,b);
        }
        line(size.y-2,details(),bar);line(size.y-1,status,bar);
    }
    void handleEvent(TEvent &e) override{
        if(e.what==evMouseDown){
            geometry();TPoint p=makeLocal(e.mouse.where);
            if(p.x>=canvas.x&&p.x<canvas.x+canvas.w&&p.y>=canvas.y&&p.y<canvas.y+canvas.h){
                uint32_t hit=page_object_hit(&doc.doc,doc.dtp_page,arrangement.scope,(p.x-canvas.x)*page_canvas_width(&doc.doc)/canvas.w,(p.y-canvas.y)*page_canvas_height(&doc.doc)/canvas.h);
                if(nodeMode){
                    nodeSync();Frame *f=nodeFrame();bool picked=false;
                    if(f)for(unsigned role=0;role<3&&!picked;role++)for(size_t i=0;i<f->path.count;i++){
                        uint16_t a,b;ArPathHandle h{i,role};if((!role&&ar_path_anchor(&f->path,i)!=i)||!ar_path_handle(&f->path,h,&a,&b))continue;
                        ArPathPoint point=ar_path_point(f->transform,a,b);
                        if(canvas.x+static_cast<int>(point.x*canvas.w/page_canvas_width(&doc.doc))!=p.x||canvas.y+static_cast<int>(point.y*canvas.h/page_canvas_height(&doc.doc))!=p.y)continue;
                        if(!role&&(e.mouse.controlKeyState&kbShift)){ar_path_node_toggle(&f->path,&nodeSelection,i);handle=h;nodeChosen=true;}else nodeSelect(f,h);
                        picked=true;break;
                    }
                    if(!picked&&hit&&ar_dtp_select(&doc,hit)){nodeReset();nodeCycle();}
                    drawView();clearEvent(e);return;
                }
                if(e.mouse.controlKeyState&kbAltShift){uint32_t id=page_object_hit_cycle(&doc.doc,doc.dtp_page,arrangement.scope,(p.x-canvas.x)*page_canvas_width(&doc.doc)/canvas.w,(p.y-canvas.y)*page_canvas_height(&doc.doc)/canvas.h,doc.dtp_selected);ar_dtp_select(&doc,id);arrangement.count=0;if(id)toggleCandidate(id);drawView();clearEvent(e);return;}
                if(hit&&(e.mouse.controlKeyState&kbCtrlShift)&&page_group(&doc.doc,hit)){ar_dtp_select(&doc,hit);enterGroup(false);drawView();clearEvent(e);return;}
                if(!hit){int dx=(p.x-canvas.x)*page_canvas_width(&doc.doc)/canvas.w,dy=(p.y-canvas.y)*page_canvas_height(&doc.doc)/canvas.h;int ex=dx,ey=dy;bool add=!!(e.mouse.controlKeyState&kbShift);
                    while(mouseEvent(e,evMouseMove)){TPoint q=makeLocal(e.mouse.where);ex=(q.x-canvas.x)*page_canvas_width(&doc.doc)/canvas.w;ey=(q.y-canvas.y)*page_canvas_height(&doc.doc)/canvas.h;}
                    if(ar_dtp_selection_box(&doc.doc,&arrangement,dx,dy,ex,ey,add)&&arrangement.count){arranging=true;ar_ws_show(&workspace,AR_WS_RIGHT);}ar_dtp_select(&doc,0);drawView();clearEvent(e);return;
                }
                // Ctrl-drag an existing selection without toggling its members.
                if(arranging&&arrangement.count&&ar_dtp_selection_contains(&arrangement,hit)&&(e.mouse.controlKeyState&kbCtrlShift)){
                    int dx=0,dy=0;
                    while(mouseEvent(e,evMouseMove)){TPoint q=makeLocal(e.mouse.where);dx=(q.x-p.x)*page_canvas_width(&doc.doc)/canvas.w;dy=(q.y-p.y)*page_canvas_height(&doc.doc)/canvas.h;snapMove(arrangement,dx,dy);drawView();}
                    snapFeedback.axes=0;if(dx||dy)transformSelected(dx,dy);drawView();clearEvent(e);return;
                }
                if(arrangeActive()||(e.mouse.controlKeyState&kbShift)){if(!arrangement.count&&doc.dtp_selected&&(e.mouse.controlKeyState&kbShift))toggleCandidate(doc.dtp_selected);if(hit&&ar_dtp_select(&doc,hit))toggleCandidate(hit);arranging=true;drawView();clearEvent(e);return;}
                if(page_group(&doc.doc,hit)){ar_dtp_select(&doc,hit);arrangement.count=0;toggleCandidate(hit);int dx=0,dy=0;
                    while(mouseEvent(e,evMouseMove)){TPoint q=makeLocal(e.mouse.where);dx=(q.x-p.x)*page_canvas_width(&doc.doc)/canvas.w;dy=(q.y-p.y)*page_canvas_height(&doc.doc)/canvas.h;snapMove(arrangement,dx,dy);drawView();}
                    snapFeedback.axes=0;if(dx||dy)transformSelected(dx,dy);drawView();clearEvent(e);return;
                }
                arrangement.count=0;
                ar_dtp_select(&doc,hit);
                Frame *f=ar_dtp_selected(&doc);
                if(f){
                    ArTransform before=f->transform;Box r=projection(before);ArDtpSelection one=arrangement;ar_dtp_selection_toggle(&doc.doc,&one,hit);
                    bool resize=(e.mouse.controlKeyState&kbShift)||(r.w>2&&r.h>2&&p.x==r.x+r.w-1&&p.y==r.y+r.h-1);
                    // Drag a single shared transform; commit exactly one undo
                    // record on mouse release rather than one per mouse move.
                    while(mouseEvent(e,evMouseMove)){
                        TPoint q=makeLocal(e.mouse.where);ArTransform next=before;
                        int dx=(q.x-p.x)*page_canvas_width(&doc.doc)/canvas.w,dy=(q.y-p.y)*page_canvas_height(&doc.doc)/canvas.h;
                        if(resize){next.rect.w+=dx;next.rect.h+=dy;}
                        else{f->transform=before;snapMove(one,dx,dy);next.rect.x+=dx;next.rect.y+=dy;}
                        f->transform=next;page_normalize(&doc.doc,f);drawView();
                    }
                    snapFeedback.axes=0;ArTransform final=f->transform;f->transform=before;
                    ar_dtp_transform(&doc,final);
                }
            }else if(sidebar&&p.x>=size.x-sidebar&&p.y>=3){
                if(paintMode){int x=p.x-(size.x-sidebar);if(p.y==3||p.y==4)paintEdit(p.y-3);else if(p.y==5)paintEdit(x<sidebar/2?2:3);else if(p.y>=6&&p.y<=9)paintEdit(p.y-2);drawView();clearEvent(e);return;}
                if(nodeMode){
                    int x=p.x-(size.x-sidebar);
                    if(p.y==5)nodeEdit(x<8?5:6);else if(p.y==6)nodeEdit(x<10?0:1);
                    else if(p.y==7)nodeEdit(2);else if(p.y==8)nodeEdit(x<9?3:4);
                    drawView();clearEvent(e);return;
                }
                if(arrangeActive()&&p.y>=size.y-9){
                    int x=p.x-(size.x-sidebar);
                    if(p.y==size.y-9){if(x<13)toggleSnap();else booleanCommand(AR_BOOL_UNION);}
                    else if(p.y==size.y-8){booleanCommand(x<12?AR_BOOL_INTERSECT:x<18?AR_BOOL_DIFFERENCE:AR_BOOL_XOR);}
                    clearEvent(e);return;
                }
                auto objects=objectRows();size_t first=0;int rows=std::max(1,arrangeActive()?size.y-12:canvas.h-1);
                if(objects.size()>static_cast<size_t>(rows))for(size_t i=0;i<objects.size();i++)if(objects[i]==doc.dtp_selected){if(i>=static_cast<size_t>(rows))first=i-(rows-1);break;}
                size_t idx=first+p.y-3;if(idx<objects.size()){auto id=objects[idx];if(ar_dtp_select(&doc,id)){if(arrangeActive())toggleCandidate(id);else arrangement.count=0;}}
            }
            drawView();clearEvent(e);return;
        }
        if(e.what!=evKeyDown){TView::handleEvent(e);return;}
        geometry();
        if(paintMode){
            if(e.keyDown.keyCode==kbEsc){togglePaint();clearEvent(e);return;}
            if(e.keyDown.textLength==1&&!(e.keyDown.controlKeyState&(kbCtrlShift|kbAltShift))){
                char c=e.keyDown.text[0];int op=c=='f'||c=='F'?0:c=='s'||c=='S'?1:c=='-'?2:c=='+'?3:c=='d'||c=='D'?4:c=='c'||c=='C'?5:c=='j'||c=='J'?6:c=='r'||c=='R'?7:-1;
                if(op>=0){paintEdit(op);drawView();clearEvent(e);return;}
            }
        }
        if(nodeMode){
            switch(e.keyDown.keyCode){
            case kbEsc:nodeMode=false;nodeReset();status="Object palette";break;
            case kbTab:nodeCycle();break;case kbShiftTab:nodeCycle(true);break;
            case kbDel:case kbBack:nodeEdit(4);break;
            case kbIns:nodeEdit(3);break;
            case kbLeft:nodeNudge(-100,0);break;case kbRight:nodeNudge(100,0);break;
            case kbUp:nodeNudge(0,-100);break;case kbDown:nodeNudge(0,100);break;
            default:
                if(e.keyDown.textLength==1&&!(e.keyDown.controlKeyState&(kbCtrlShift|kbAltShift))){
                    char c=e.keyDown.text[0];Frame *f=nodeFrame();
                    if(c==' '&&f&&nodeChosen&&!handle.role)ar_path_node_toggle(&f->path,&nodeSelection,handle.segment);
                    else if(c=='c'||c=='C')nodeEdit(0);else if(c=='s'||c=='S')nodeEdit(1);else if(c=='y'||c=='Y')nodeEdit(2);
                    else if(c=='i'||c=='I')nodeEdit(3);else if(c=='a'||c=='A')nodeEdit(5);else if(c=='n'||c=='N')nodeEdit(6);
                    else {TView::handleEvent(e);return;}
                }else {TView::handleEvent(e);return;}break;
            }drawView();clearEvent(e);return;
        }
        if(arrangeActive()){
            syncArrange();
            if(e.keyDown.keyCode==kbEsc){if(arrangement.scope){enterGroup(true);drawView();clearEvent(e);return;}arrangement.count=0;arranging=false;status="Object palette";drawView();clearEvent(e);return;}
            if(e.keyDown.textLength==1&&!(e.keyDown.controlKeyState&(kbCtrlShift|kbAltShift))){
                char c=e.keyDown.text[0];
                if(c>='1'&&c<='9')applyArrange(static_cast<ArArrangeMode>(c-'1'));
                else if(c==' '){if(doc.dtp_selected)toggleCandidate(doc.dtp_selected);}
                else if(c=='a'||c=='A'){if(!ar_dtp_selection_all(&doc.doc,&arrangement))status="Selection exceeds 128 objects";}
                else if(c=='n'||c=='N')arrangement.count=0;
                else if(c=='s'||c=='S'){if(ar_dtp_selection_similar(&doc.doc,&arrangement,doc.dtp_selected))status="Similar objects selected";}
                else if(c=='g'||c=='G')groupEdit(false);
                else if(c=='u'||c=='U')groupEdit(true);
                else if(c=='m'||c=='M')toggleSnap();
                else if(c=='b'||c=='B')booleanCommand(AR_BOOL_UNION);
                else if(c=='i'||c=='I')booleanCommand(AR_BOOL_INTERSECT);
                else if(c=='d'||c=='D')booleanCommand(AR_BOOL_DIFFERENCE);
                else if(c=='x'||c=='X')booleanCommand(AR_BOOL_XOR);
                else if(c=='+'||c=='-')transformSelected(0,0,c=='+'?1.1:1./1.1);
                else if(c=='r'||c=='R')transformSelected(0,0,1.,15);
                else {TView::handleEvent(e);return;}
                drawView();clearEvent(e);return;
            }
            if(e.keyDown.keyCode==kbLeft||e.keyDown.keyCode==kbRight||e.keyDown.keyCode==kbUp||e.keyDown.keyCode==kbDown){auto k=e.keyDown.keyCode;transformSelected(k==kbLeft?-8:k==kbRight?8:0,k==kbUp?-8:k==kbDown?8:0);drawView();clearEvent(e);return;}
        }
        bool used=true,shift=!!(e.keyDown.controlKeyState&kbShift);
        switch(e.keyDown.keyCode){
        case kbTab:if(!arrangeActive())arrangement.count=0;ar_dtp_cycle(&doc,!shift);break;
        case kbShiftTab:if(!arrangeActive())arrangement.count=0;ar_dtp_cycle(&doc,0);break;
        case kbLeft:ar_dtp_step(&doc,-8,0,shift);break;
        case kbRight:ar_dtp_step(&doc,8,0,shift);break;
        case kbUp:ar_dtp_step(&doc,0,-8,shift);break;
        case kbDown:ar_dtp_step(&doc,0,8,shift);break;
        case kbPgUp:if(doc.dtp_page)ar_dtp_page(&doc,doc.dtp_page-1);break;
        case kbPgDn:if(doc.dtp_page+1<doc.doc.page_count)ar_dtp_page(&doc,doc.dtp_page+1);break;
        case kbEnter:enterGroup(false);break;
        case kbEsc:if(arrangement.scope)enterGroup(true);else {arrangement.count=0;ar_dtp_select(&doc,0);}break;
        default:used=false;break;
        }
        if(used){drawView();clearEvent(e);}else TView::handleEvent(e);
    }
};
