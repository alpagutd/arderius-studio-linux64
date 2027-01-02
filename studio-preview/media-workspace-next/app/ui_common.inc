/* Application binding for shared directory browser and dropdown geometry. */
enum{M_NEW=1,M_OPEN,M_SAVE,M_SAVE_AS,M_PDF,M_EXIT,M_UNDO,M_REDO,M_EDIT_TEXT,M_DELETE,
 M_PAGE,M_SHEET,M_TEXT,M_DRAW_TEXT,M_TABLE,M_CHART,M_IMAGE,M_RECT,M_ELLIPSE,M_FRONT,M_BACK,M_LINK,M_PREV,M_NEXT,M_ADD_PAGE,M_WIZARD,M_DEMO,M_IMPORT_SHEET,M_ABOUT,M_WORD_NEW,M_SHEET_NEW,M_DTP_NEW,M_WORD_BOLD,M_WORD_SMALLER,M_WORD_LARGER,M_WORD_ALIGN,M_SELECT_ALL,M_CHART_TOGGLE,M_BIND_CHART,M_EDIT_CELL,M_FIND,M_REPLACE,M_FIND_NEXT,M_WORD_CUT,M_WORD_COPY,M_WORD_PASTE,M_WORD_COLOR,M_WORD_LEFT,M_WORD_CENTER,M_WORD_RIGHT,M_WORD_PORTRAIT,M_WORD_LANDSCAPE,M_WORD_MARGIN_LESS,M_WORD_MARGIN_MORE,M_SHEET_COPY,M_SHEET_PASTE,M_SHEET_CLEAR,M_SHEET_FILL_DOWN,M_SHEET_FILL_RIGHT,M_SHEET_GO,M_SHEET_SUM,M_SHEET_AVG,M_SHEET_MIN,M_SHEET_MAX,M_SHEET_COUNT,M_OPEN_TEXT,M_EXPORT_TEXT,M_OPEN_CSV,M_EXPORT_CSV,M_DATABASE,M_WORD_SPELL,M_WORD_SPELL_REPLACE,M_SHEET_VAR,M_SHEET_STDEV,M_SHEET_DET,M_WORD_ITALIC,M_WORD_UNDER,M_WORD_JUSTIFY,M_WORD_FONT0,M_WORD_FONT1,M_WORD_FONT2,M_WORD_FONT3,M_WORD_FONT4,M_WORD_FONT5,M_WORD_CLEAR,M_WORD_INDENT_LESS,M_WORD_INDENT_MORE,M_WORD_SPACE_LESS,M_WORD_SPACE_MORE,M_WORD_AFTER_LESS,M_WORD_AFTER_MORE,M_WORD_HEADING,M_WORD_BODY,M_WORD_PARA_CLEAR,M_STORY_BACK,M_WORD_FONT_FIND,M_WORD_FONT_IMPORT,M_WORD_FONT_FOLDER,M_WORD_FONT_REFRESH,M_LUA_MACRO,M_PAPER_SETUP,M_ZOOM_SETUP,M_FIT_PAGE,M_FIT_WIDTH,M_STYLE_BODY,M_STYLE_TITLE,M_STYLE_H1,M_STYLE_H2,M_STYLE_QUOTE,M_STYLE_CAPTION,M_ARRANGE,M_NAMED_LAYERS,M_WINDOW_PALETTE,M_WINDOW_TOOLBOX,M_WINDOW_FOCUS,M_WINDOW_RESET,M_WINDOW_WIDER,M_WINDOW_NARROWER,M_WINDOW_ARRANGE,M_VECTOR_NEW,M_DRAW_RECT,M_DRAW_ELLIPSE,M_SVG,M_DRAW_LINE,M_DRAW_CURVE,M_PATH_SPEC,M_CONVERT_PATH,M_PEN_TOOL,M_NODE_TOOL,M_EDIT_PATH,M_STROKE_WIDTH,M_GROUP,M_UNGROUP,M_PRECISION,M_SMART_SNAP,M_BOOL_UNION,M_BOOL_INTERSECT,M_BOOL_SUBTRACT,M_BOOL_XOR,M_PAINT};
#define MI(l,c) {l,c}
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
static const ArMenuItem fm[]={MI("New",M_NEW),MI("Open...",M_OPEN),MI("Save",M_SAVE),MI("Save As...",M_SAVE_AS),MI("Export PDF...",M_PDF),MI("Exit",M_EXIT)};
static const ArMenuItem em[]={MI("Undo  F7",M_UNDO),MI("Redo  F8",M_REDO),MI("Edit Text  F2",M_EDIT_TEXT),MI("Edit Table Cell  F2",M_EDIT_CELL),MI("Delete Object",M_DELETE)};
static const ArMenuItem vm[]={MI("Page Design",M_PAGE),MI("Spreadsheet",M_SHEET),MI("Zoom...",M_ZOOM_SETUP),MI("Fit Page",M_FIT_PAGE),MI("Fit Width",M_FIT_WIDTH)};
static const ArMenuItem im[]={MI("Text Frame",M_TEXT),MI("Draw Text Frame...",M_DRAW_TEXT),MI("Table Frame",M_TABLE),MI("Live Chart",M_CHART),MI(IMAGE_MENU_LABEL,M_IMAGE),MI("Rectangle",M_RECT),MI("Ellipse",M_ELLIPSE),MI("Draw Line",M_DRAW_LINE),MI("Draw Bezier",M_DRAW_CURVE),MI("Path commands...",M_PATH_SPEC),MI("Pen Tool",M_PEN_TOOL),MI("Node Tool",M_NODE_TOOL)};
static const ArMenuItem om[]={MI("Bring to Front",M_FRONT),MI("Send to Back",M_BACK),MI(AR_DTP_ARRANGE_LABEL,M_ARRANGE),MI(AR_DTP_LAYERS_LABEL,M_NAMED_LAYERS),MI("Link Text Flow",M_LINK),MI("Delete Object",M_DELETE),MI("Convert to Path",M_CONVERT_PATH),MI("Edit Path...",M_EDIT_PATH),MI("Stroke Width...",M_STROKE_WIDTH),MI("Group  Ctrl+G",M_GROUP),MI("Ungroup  Ctrl+Shift+G",M_UNGROUP),MI("Fill & Stroke...",M_PAINT),MI("Precision Palette...",M_PRECISION),MI("Smart Snap  Ctrl+M",M_SMART_SNAP),MI("Union",M_BOOL_UNION),MI("Intersect",M_BOOL_INTERSECT),MI("Subtract",M_BOOL_SUBTRACT),MI("XOR",M_BOOL_XOR)};
static const ArMenuItem pm[]={MI("Previous Page",M_PREV),MI("Next Page",M_NEXT),MI("Add Blank Page",M_ADD_PAGE),MI("Paper Size...",M_PAPER_SETUP)};
static const ArMenuItem tm[]={MI("Report / Catalog Wizard...",M_WIZARD),MI("Load Demo",M_DEMO),MI("Import Worksheet...",M_IMPORT_SHEET)
#ifdef ARD_LINUX_LUA
,MI("Run Lua Macro...",M_LUA_MACRO)
#endif
};
static const ArMenuItem hm[]={MI("About Arderius Office",M_ABOUT)};
static const ArMenuItem wm[]={MI("Word Processor - new",M_WORD_NEW),MI("Spreadsheet - new",M_SHEET_NEW),MI("DTP / Page Layout - new",M_DTP_NEW),MI("Vector Drawing - new",M_VECTOR_NEW)};
static const ArMenuItem word_file[]={MI("New",M_NEW),MI("Open...",M_OPEN),MI("Save",M_SAVE),MI("Save As...",M_SAVE_AS),MI("Export PDF...",M_PDF),MI("Import Text...",M_OPEN_TEXT),MI("Export Text...",M_EXPORT_TEXT),MI("Exit",M_EXIT)};
static const ArMenuItem sheet_file[]={MI("New",M_NEW),MI("Open...",M_OPEN),MI("Save",M_SAVE),MI("Save As...",M_SAVE_AS),MI("Export PDF...",M_PDF),MI("Import CSV...",M_OPEN_CSV),MI("Export CSV (values)...",M_EXPORT_CSV),MI("Exit",M_EXIT)};
static const ArMenuItem word_edit[]={MI("Undo  F7",M_UNDO),MI("Redo  F8",M_REDO),MI("Select All  Ctrl+A",M_SELECT_ALL),MI("Cut  Ctrl+X",M_WORD_CUT),MI("Copy  Ctrl+C",M_WORD_COPY),MI("Paste  Ctrl+V",M_WORD_PASTE),MI("Find...  Ctrl+F",M_FIND),MI("Find Next  F3",M_FIND_NEXT),MI("Replace...  Ctrl+H",M_REPLACE)};
static const ArMenuItem word_format[]={MI("Bold  Ctrl+B",M_WORD_BOLD),MI("Smaller text",M_WORD_SMALLER),MI("Larger text",M_WORD_LARGER),MI("Italic  Ctrl+I",M_WORD_ITALIC),MI("Underline  Ctrl+U",M_WORD_UNDER),MI("Align Left  Ctrl+L",M_WORD_LEFT),MI("Align Center  Ctrl+E",M_WORD_CENTER),MI("Align Right  Ctrl+R",M_WORD_RIGHT),MI("Justify",M_WORD_JUSTIFY),MI("Text Color",M_WORD_COLOR),MI("Clear Character Format",M_WORD_CLEAR)};
static const ArMenuItem word_fonts[]={
#ifdef ARD_LINUX_TYPOGRAPHY
MI("Find Font...",M_WORD_FONT_FIND),MI("Import Font File...",M_WORD_FONT_IMPORT),MI("Import Font Folder...",M_WORD_FONT_FOLDER),MI("Refresh Font Library",M_WORD_FONT_REFRESH),
#endif
MI("Sans",M_WORD_FONT0),MI("Serif",M_WORD_FONT1),MI("Monospace",M_WORD_FONT2),MI("DejaVu Sans",M_WORD_FONT3),MI("DejaVu Serif",M_WORD_FONT4),MI("Liberation Sans",M_WORD_FONT5),MI("Heading 22 pt",M_WORD_HEADING),MI("Body 12 pt",M_WORD_BODY)};
static const ArMenuItem word_para[]={MI("Style: Body",M_STYLE_BODY),MI("Style: Title",M_STYLE_TITLE),MI("Style: Heading 1",M_STYLE_H1),MI("Style: Heading 2",M_STYLE_H2),MI("Style: Quote",M_STYLE_QUOTE),MI("Style: Caption",M_STYLE_CAPTION),MI("Decrease First-line Indent",M_WORD_INDENT_LESS),MI("Increase First-line Indent",M_WORD_INDENT_MORE),MI("Decrease Line Spacing",M_WORD_SPACE_LESS),MI("Increase Line Spacing",M_WORD_SPACE_MORE),MI("Decrease Paragraph Gap",M_WORD_AFTER_LESS),MI("Increase Paragraph Gap",M_WORD_AFTER_MORE),MI("Clear Paragraph Format",M_WORD_PARA_CLEAR)};
static const ArMenuItem story_file[]={MI("Back to Page Layout  Esc",M_STORY_BACK),MI("Save",M_SAVE),MI("Save As...",M_SAVE_AS),MI("Export PDF...",M_PDF)};
static const ArMenuItem word_layout_menu[]={MI("Portrait",M_WORD_PORTRAIT),MI("Landscape",M_WORD_LANDSCAPE),MI("Narrower Margins",M_WORD_MARGIN_LESS),MI("Wider Margins",M_WORD_MARGIN_MORE),MI("Export PDF...",M_PDF),MI("Paper Size...",M_PAPER_SETUP),MI("Zoom...",M_ZOOM_SETUP),MI("Fit Page",M_FIT_PAGE),MI("Fit Width",M_FIT_WIDTH)};
#ifdef ARD_LINUX_OFFICE_LIBS
static const ArMenuItem word_tools[]={MI("Check Next Spelling",M_WORD_SPELL),MI("Use First Suggestion",M_WORD_SPELL_REPLACE)
#ifdef ARD_LINUX_LUA
,MI("Run Lua Macro...",M_LUA_MACRO)
#endif
};
#endif
static const ArMenuItem sheet_edit[]={MI("Undo  F7",M_UNDO),MI("Redo  F8",M_REDO),MI("Copy Range  Ctrl+C",M_SHEET_COPY),MI("Paste Range  Ctrl+V",M_SHEET_PASTE),MI("Clear Range  Del",M_SHEET_CLEAR),MI("Fill Down  Ctrl+D",M_SHEET_FILL_DOWN),MI("Fill Right  Ctrl+R",M_SHEET_FILL_RIGHT),MI("Go to Cell...  Ctrl+G",M_SHEET_GO)};
static const ArMenuItem sheet_view[]={MI("Show / Hide Chart",M_CHART_TOGGLE)};
static const ArMenuItem sheet_data[]={MI("Bind Chart to Cell",M_BIND_CHART),MI("Import Worksheet...",M_IMPORT_SHEET)
#ifdef ARD_LINUX_DATABASE
,MI("Database Palette",M_DATABASE)
#endif
};
static const ArMenuItem sheet_formula[]={MI("SUM",M_SHEET_SUM),MI("AVERAGE",M_SHEET_AVG),MI("MIN",M_SHEET_MIN),MI("MAX",M_SHEET_MAX),MI("COUNT",M_SHEET_COUNT),MI("Edit Formula  F2",M_EDIT_CELL),MI("Variance (sample)",M_SHEET_VAR),MI("Std Deviation (sample)",M_SHEET_STDEV),MI("Matrix Determinant",M_SHEET_DET)};
static const ArMenuItem sheet_tools[]={MI("Load Spreadsheet Demo",M_DEMO)
#ifdef ARD_LINUX_LUA
,MI("Run Lua Macro...",M_LUA_MACRO)
#endif
};
static const ArMenuItem home_file[]={MI("Open Document...",M_OPEN),MI("Load DTP Demo",M_DEMO),MI("Exit",M_EXIT)};
static const ArMenuItem window_items[]={MI("Toggle Properties Palette",M_WINDOW_PALETTE),MI("Toggle Toolbox",M_WINDOW_TOOLBOX),MI("Focus Mode",M_WINDOW_FOCUS),MI("Reset Workspace",M_WINDOW_RESET),MI("Wider Palette",M_WINDOW_WIDER),MI("Narrower Palette",M_WINDOW_NARROWER),MI("Arrange Palette",M_WINDOW_ARRANGE)};
static ArWorkspace *office_workspace(void){return is_word_view()?&office_word_ws:model.mode==AR_MODE_SHEET?&office_sheet_ws:graphics_workspace();}
static const ArMenuGroup groups[]={{"File",fm,COUNT(fm)},{"Edit",em,COUNT(em)},{"View",vm,COUNT(vm)},{"Insert",im,COUNT(im)},{"Object",om,COUNT(om)},{"Page",pm,COUNT(pm)},{"Tools",tm,COUNT(tm)},{"Workspace",wm,COUNT(wm)},{"Window",window_items,COUNT(window_items)},{"Help",hm,COUNT(hm)}};
static const ArMenuGroup word_groups[]={{"File",word_file,COUNT(word_file)},{"Edit",word_edit,COUNT(word_edit)},{"Format",word_format,COUNT(word_format)},{"Font",word_fonts,COUNT(word_fonts)},{"Workspace",wm,COUNT(wm)},{"Layout",word_layout_menu,COUNT(word_layout_menu)},{"Paragraph",word_para,COUNT(word_para)},
#ifdef ARD_LINUX_OFFICE_LIBS
{"Tools",word_tools,COUNT(word_tools)},
#endif
{"Window",window_items,COUNT(window_items)},{"Help",hm,COUNT(hm)}};
static const ArMenuGroup story_groups[]={{"File",story_file,COUNT(story_file)},{"Edit",word_edit,COUNT(word_edit)},{"Format",word_format,COUNT(word_format)},{"Font",word_fonts,COUNT(word_fonts)},{"Paragraph",word_para,COUNT(word_para)},{"Window",window_items,COUNT(window_items)}
#ifdef ARD_LINUX_OFFICE_LIBS
,{"Tools",word_tools,COUNT(word_tools)}
#endif
};
static const ArMenuGroup sheet_groups[]={{"File",sheet_file,COUNT(sheet_file)},{"Edit",sheet_edit,COUNT(sheet_edit)},{"View",sheet_view,COUNT(sheet_view)},{"Data",sheet_data,COUNT(sheet_data)},{"Tools",sheet_tools,COUNT(sheet_tools)},{"Workspace",wm,COUNT(wm)},{"Formula",sheet_formula,COUNT(sheet_formula)},{"Window",window_items,COUNT(window_items)},{"Help",hm,COUNT(hm)}};
static const ArMenuItem vector_file[]={MI("New",M_NEW),MI("Open...",M_OPEN),MI("Save",M_SAVE),MI("Save As...",M_SAVE_AS),MI("Export PDF...",M_PDF),MI("Export SVG...",M_SVG),MI("Exit",M_EXIT)};
static const ArMenuItem vector_edit[]={MI("Undo  F7",M_UNDO),MI("Redo  F8",M_REDO),MI("Delete Object",M_DELETE)};
static const ArMenuItem vector_insert[]={MI("Draw Rectangle",M_DRAW_RECT),MI("Draw Ellipse",M_DRAW_ELLIPSE),MI("Add Rectangle",M_RECT),MI("Add Ellipse",M_ELLIPSE),MI("Draw Line",M_DRAW_LINE),MI("Draw Bezier",M_DRAW_CURVE),MI("Path commands...",M_PATH_SPEC),MI("Pen Tool",M_PEN_TOOL),MI("Node Tool",M_NODE_TOOL)};
static const ArMenuItem vector_object[]={MI("Bring to Front",M_FRONT),MI("Send to Back",M_BACK),MI(AR_DTP_ARRANGE_LABEL,M_ARRANGE),MI(AR_DTP_LAYERS_LABEL,M_NAMED_LAYERS),MI("Delete Object",M_DELETE),MI("Convert to Path",M_CONVERT_PATH),MI("Edit Path...",M_EDIT_PATH),MI("Stroke Width...",M_STROKE_WIDTH),MI("Group  Ctrl+G",M_GROUP),MI("Ungroup  Ctrl+Shift+G",M_UNGROUP),MI("Fill & Stroke...",M_PAINT),MI("Precision Palette...",M_PRECISION),MI("Smart Snap  Ctrl+M",M_SMART_SNAP),MI("Union",M_BOOL_UNION),MI("Intersect",M_BOOL_INTERSECT),MI("Subtract",M_BOOL_SUBTRACT),MI("XOR",M_BOOL_XOR)};
static const ArMenuItem vector_view[]={MI("Paper Size...",M_PAPER_SETUP),MI("Zoom...",M_ZOOM_SETUP),MI("Fit Page",M_FIT_PAGE),MI("Fit Width",M_FIT_WIDTH)};
static const ArMenuGroup vector_groups[]={{"File",vector_file,COUNT(vector_file)},{"Edit",vector_edit,COUNT(vector_edit)},{"View",vector_view,COUNT(vector_view)},{"Draw",vector_insert,COUNT(vector_insert)},{"Object",vector_object,COUNT(vector_object)},{"Workspace",wm,COUNT(wm)},{"Window",window_items,COUNT(window_items)},{"Help",hm,COUNT(hm)}};
static const ArMenuGroup home_groups[]={{"File",home_file,COUNT(home_file)},{"Workspace",wm,COUNT(wm)},{"Help",hm,COUNT(hm)}};
static void mode_refresh(void){
 if(!has_doc)ar_menu_init(&menu,home_groups,COUNT(home_groups));
 else if(story_edit_id)ar_menu_init(&menu,story_groups,COUNT(story_groups));
 else if(model.mode==AR_MODE_WORD)ar_menu_init(&menu,word_groups,COUNT(word_groups));
 else if(model.mode==AR_MODE_SHEET)ar_menu_init(&menu,sheet_groups,COUNT(sheet_groups));
 else if(model.mode==AR_MODE_VECTOR)ar_menu_init(&menu,vector_groups,COUNT(vector_groups));
 else ar_menu_init(&menu,groups,COUNT(groups));
}
static char file_name[AR_FILE_PATH],overwrite_path[AR_FILE_PATH];
static char picker_note[160];
static void ui_initialize(void){ar_file_init(&browser);ar_menu_init(&menu,groups,COUNT(groups));ar_file_home(home_path,sizeof home_path,"studio.kex");}
static void ui_cleanup(void){ar_file_free(&browser);
#ifdef ARD_LINUX_TYPOGRAPHY
font_picker_close();
#endif
}
static int enabled(int a){Frame *f=page_find(&model,selected);switch(a){
 case M_PAPER_SETUP:return model.mode!=AR_MODE_SHEET;case M_ZOOM_SETUP:case M_FIT_PAGE:case M_FIT_WIDTH:return model.mode!=AR_MODE_SHEET&&(page_mode||is_word_view());case M_LUA_MACRO:return has_doc;
#ifdef ARD_LINUX_TYPOGRAPHY
 case M_WORD_FONT_FIND:return ar_type_available();case M_WORD_FONT_IMPORT:case M_WORD_FONT_FOLDER:case M_WORD_FONT_REFRESH:return ar_font_library_available();
#endif
case M_STYLE_BODY:case M_STYLE_TITLE:case M_STYLE_H1:case M_STYLE_H2:case M_STYLE_QUOTE:case M_STYLE_CAPTION:
case M_WORD_ITALIC:case M_WORD_UNDER:case M_WORD_JUSTIFY:case M_WORD_FONT0:case M_WORD_FONT1:case M_WORD_FONT2:case M_WORD_FONT3:case M_WORD_FONT4:case M_WORD_FONT5:case M_WORD_CLEAR:case M_WORD_INDENT_LESS:case M_WORD_INDENT_MORE:case M_WORD_SPACE_LESS:case M_WORD_SPACE_MORE:case M_WORD_AFTER_LESS:case M_WORD_AFTER_MORE:case M_WORD_HEADING:case M_WORD_BODY:case M_WORD_PARA_CLEAR:
#ifdef ARD_LINUX_TYPOGRAPHY
 return ar_type_available();
#else
 return 0;
#endif
 case M_BOOL_UNION:case M_BOOL_INTERSECT:case M_BOOL_SUBTRACT:case M_BOOL_XOR:return page_mode&&!story_edit_id&&ar_dtp_boolean_available(&model,&arrange_selection);case M_PAINT:case M_PRECISION:case M_SMART_SNAP:case M_GROUP:case M_UNGROUP:case M_WINDOW_ARRANGE:case M_WINDOW_TOOLBOX:return has_doc&&ar_graphics_mode(model.mode)&&page_mode&&!story_edit_id;case M_WINDOW_PALETTE:case M_WINDOW_FOCUS:case M_WINDOW_RESET:case M_WINDOW_WIDER:case M_WINDOW_NARROWER:return has_doc&&(!ar_graphics_mode(model.mode)||page_mode||story_edit_id);case M_NAMED_LAYERS:case M_ARRANGE:return page_mode&&ar_dtp_action_available(&model,current_page,a==M_ARRANGE?AR_DTP_ARRANGE:AR_DTP_NAMED_LAYERS);case M_EDIT_TEXT:case M_LINK:return page_mode&&f&&f->kind==F_TEXT;case M_EDIT_CELL:return model.mode==AR_MODE_SHEET||(page_mode&&f&&f->kind==F_TABLE);case M_EDIT_PATH:return page_mode&&f&&f->kind==F_PATH&&page_frame_editable(&model,f);case M_STROKE_WIDTH:return page_mode&&f&&ar_vector_kind(f->kind)&&(page_frame_paint(f).flags&AR_PAINT_STROKE)&&page_frame_editable(&model,f);case M_CONVERT_PATH:return page_mode&&page_frame_editable(&model,f)&&(f->kind==F_RECT||f->kind==F_ELLIPSE);case M_DELETE:case M_FRONT:case M_BACK:return page_mode&&f;case M_PREV:return current_page>0;case M_NEXT:return current_page+1<model.page_count;case M_UNDO:return history.cursor>0;case M_REDO:return history.cursor<history.count;default:return 1;}}
static void run_menu(int a){path_ui_reset();inline_edit=0;place_kind=placing=0;if(!commit())return;Frame *f=page_find(&model,selected);switch(a){
#ifdef ARD_LINUX_LUA
 case M_LUA_MACRO:picker_open(12);break;
#endif
 case M_NEW:action(2);break;case M_OPEN:action(3);break;case M_SAVE:action(4);break;case M_SAVE_AS:picker_open(3);break;case M_PDF:export_pdf();break;case M_EXIT:action(6);break;
 case M_UNDO:if(model.mode==AR_MODE_WORD||story_edit_id)word_undo(0);else history_action(0);break;case M_REDO:if(model.mode==AR_MODE_WORD||story_edit_id)word_undo(1);else history_action(1);break;case M_EDIT_TEXT:edit_text();break;case M_EDIT_CELL:if(model.mode==AR_MODE_SHEET){sheet_multi=0;begin(1);break;}if(f&&f->kind==F_TABLE){ArRect cell;if(!page_table_rect(f,row,col,&cell))focus_table(f,f->row,f->col);else focus_table(f,row,col);begin(1);}break;case M_DELETE:if(f){if(page_delete(&model,selected)){barrier();selector_clear();if(link_from==selected)link_from=0;selected=table_focus=0;dirty=1;message("Object removed.");}else message("Ungroup before deleting a member.");}break;
 case M_WORD_NEW:action(22);break;case M_SHEET_NEW:action(23);break;case M_DTP_NEW:action(21);break;case M_VECTOR_NEW:action(24);break;case M_DRAW_RECT:draw_tool(F_RECT);break;case M_DRAW_ELLIPSE:draw_tool(F_ELLIPSE);break;case M_SVG:picker_open(13);break;case M_DRAW_LINE:page_mode=1;draw_path_tool(0);break;case M_DRAW_CURVE:page_mode=1;draw_path_tool(1);break;case M_PEN_TOOL:page_mode=1;pen_tool();break;case M_NODE_TOOL:page_mode=1;node_tool();break;case M_EDIT_PATH:path_edit_open();break;case M_STROKE_WIDTH:path_width_open();break;case M_CONVERT_PATH:if(page_convert_path(&model,selected)){barrier();dirty=1;message("Shape converted to editable path geometry.");}else message("Select an unlocked rectangle or ellipse.");break;case M_PATH_SPEC:page_mode=1;modal_begin(4,"stroke M 0 0 C 3000 0 7000 10000 10000 10000");break;
 case M_STORY_BACK:story_edit_end();break;
 case M_WORD_ITALIC:word_style(6);break;case M_WORD_UNDER:word_style(7);break;case M_WORD_JUSTIFY:word_style(13);break;
 #ifdef ARD_LINUX_TYPOGRAPHY
 case M_WORD_FONT_FIND:font_picker_open();break;case M_WORD_FONT_IMPORT:picker_open(10);break;case M_WORD_FONT_FOLDER:picker_open(11);break;case M_WORD_FONT_REFRESH:font_refresh_ui();break;
 #endif
 case M_WORD_FONT0:case M_WORD_FONT1:case M_WORD_FONT2:case M_WORD_FONT3:case M_WORD_FONT4:case M_WORD_FONT5:word_style(a-M_WORD_FONT0+20);break;
 case M_WORD_CLEAR:word_style(26);break;case M_WORD_INDENT_LESS:case M_WORD_INDENT_MORE:case M_WORD_SPACE_LESS:case M_WORD_SPACE_MORE:case M_WORD_AFTER_LESS:case M_WORD_AFTER_MORE:word_style(a-M_WORD_INDENT_LESS+30);break;
 case M_STYLE_BODY:case M_STYLE_TITLE:case M_STYLE_H1:case M_STYLE_H2:case M_STYLE_QUOTE:case M_STYLE_CAPTION:word_preset((ArParagraphPreset)(a-M_STYLE_BODY));break;
 case M_WORD_HEADING:case M_WORD_BODY:case M_WORD_PARA_CLEAR:word_style(a-M_WORD_HEADING+36);break;
 case M_WORD_BOLD:word_style(1);break;case M_WORD_SMALLER:word_style(2);break;case M_WORD_LARGER:word_style(3);break;case M_WORD_ALIGN:word_style(4);break;case M_SELECT_ALL:word_all();break;
 case M_OPEN_TEXT:action(8);break;case M_EXPORT_TEXT:picker_open(7);break;case M_OPEN_CSV:action(9);break;case M_EXPORT_CSV:picker_open(9);break;
 case M_FIND:pro_open(1);break;case M_REPLACE:pro_open(1);tool_field=1;break;case M_FIND_NEXT:pro_find_next();break;
 #ifdef ARD_LINUX_OFFICE_LIBS
 case M_WORD_SPELL:case M_WORD_SPELL_REPLACE:word_spell(a==M_WORD_SPELL_REPLACE);break;
#endif
 case M_WORD_CUT:case M_WORD_COPY:case M_WORD_PASTE:word_clip_action(a-M_WORD_CUT+1);break;
 case M_WORD_COLOR:word_style(5);break;case M_WORD_LEFT:case M_WORD_CENTER:case M_WORD_RIGHT:word_style(a-M_WORD_LEFT+10);break;
 case M_PAPER_SETUP:paper_open();break;case M_ZOOM_SETUP:zoom_open();break;case M_FIT_PAGE:zoom_set(0);break;case M_FIT_WIDTH:zoom_set(-1);break;
 case M_WORD_PORTRAIT:case M_WORD_LANDSCAPE:case M_WORD_MARGIN_LESS:case M_WORD_MARGIN_MORE:{ArOfficeLayout l=model.layout;if(a==M_WORD_PORTRAIT||a==M_WORD_LANDSCAPE)l.word_landscape=a==M_WORD_LANDSCAPE;else if(a==M_WORD_MARGIN_LESS)l.word_margin=l.word_margin>25?l.word_margin-10:15;else l.word_margin=l.word_margin<65?l.word_margin+10:75;layout_apply(l);break;}
 case M_SHEET_COPY:case M_SHEET_PASTE:case M_SHEET_CLEAR:case M_SHEET_FILL_DOWN:case M_SHEET_FILL_RIGHT:sheet_cmd(a-M_SHEET_COPY+1);break;case M_SHEET_GO:tool_address[0]=0;pro_open(2);break;
 case M_SHEET_VAR:sheet_calc("VAR.S");break;case M_SHEET_STDEV:sheet_calc("STDEV.S");break;case M_SHEET_DET:sheet_calc("MDETERM");break;
 case M_SHEET_SUM:case M_SHEET_AVG:case M_SHEET_MIN:case M_SHEET_MAX:case M_SHEET_COUNT:{const char *fn[]={"SUM","AVERAGE","MIN","MAX","COUNT"};sheet_calc(fn[a-M_SHEET_SUM]);break;}
 #ifdef ARD_LINUX_DATABASE
 case M_DATABASE:office_db_toggle();break;
#endif
 case M_CHART_TOGGLE:if(!sheet_chart||ar_ws_visible(&office_sheet_ws,AR_WS_RIGHT))sheet_chart=!sheet_chart;ar_ws_show(&office_sheet_ws,AR_WS_RIGHT);visible();break;case M_BIND_CHART:action(5);break;
 case M_PAGE:table_focus=0;page_mode=1;break;case M_SHEET:table_focus=0;page_mode=0;visible();break;
 case M_TEXT:page_mode=1;add_frame(F_TEXT);break;case M_DRAW_TEXT:page_mode=1;draw_tool(F_TEXT);break;case M_TABLE:page_mode=1;add_frame(F_TABLE);break;case M_CHART:page_mode=1;add_frame(F_CHART);break;case M_IMAGE:page_mode=1;add_frame(F_IMAGE);break;case M_RECT:page_mode=1;add_frame(F_RECT);break;case M_ELLIPSE:page_mode=1;add_frame(F_ELLIPSE);break;
 case M_WINDOW_PALETTE:ar_ws_toggle(office_workspace(),AR_WS_RIGHT);message(ar_ws_visible(office_workspace(),AR_WS_RIGHT)?"Properties palette shown.":"Properties palette hidden.");break;
 case M_WINDOW_TOOLBOX:ar_ws_toggle(office_workspace(),AR_WS_LEFT);message(ar_ws_visible(office_workspace(),AR_WS_LEFT)?"Toolbox shown.":"Toolbox hidden.");break;
 case M_WINDOW_FOCUS:ar_ws_focus(office_workspace());message(office_workspace()->focus?"Focus mode: palettes temporarily hidden.":"Workspace restored.");break;
 case M_WINDOW_ARRANGE:arrange_open();break;
 case M_WINDOW_RESET:ar_ws_reset(office_workspace());message("Default workspace restored.");break;
 case M_WINDOW_WIDER:case M_WINDOW_NARROWER:{ArWorkspace *w=office_workspace();ar_ws_show(w,AR_WS_RIGHT);ar_ws_resize(w,AR_WS_RIGHT,a==M_WINDOW_WIDER?32:-32,OFFICE_DOCK_MIN,OFFICE_DOCK_MAX);message("Palette width changed.");break;}
 case M_PAINT:paint_open();break;case M_PRECISION:precision_open();break;case M_SMART_SNAP:precision_toggle();break;case M_BOOL_UNION:case M_BOOL_INTERSECT:case M_BOOL_SUBTRACT:case M_BOOL_XOR:precision_boolean((ArBoolean)(a-M_BOOL_UNION));break;
 case M_GROUP:case M_UNGROUP:selector_group(a==M_UNGROUP);break;
 case M_NAMED_LAYERS:tool_address[0]=0;pro_open(8);break;
 case M_ARRANGE:snprintf(tool_address,sizeof tool_address,"left%s",f?" ":"");if(f)snprintf(tool_address,sizeof tool_address,"left %u",f->id);pro_open(7);break;
 case M_FRONT:case M_BACK:if(f){if(page_layer(&model,selected,a==M_FRONT)){barrier();dirty=1;}else message("Cannot split a group interval.");}break;case M_LINK:if(f){link_from=selected;message("Choose an empty text frame to continue the story.");}break;
 case M_PREV:page_mode=1;switch_page(-1);break;case M_NEXT:page_mode=1;switch_page(1);break;case M_ADD_PAGE:page_mode=1;if(model.page_count<UINT32_MAX){barrier();current_page=model.page_count++;selected=table_focus=0;layer_view=1;layer_first=0;dirty=1;message("Blank page added.");}break;
 case M_WIZARD:page_mode=1;modal_begin(3,"report");break;case M_DEMO:action(1);break;case M_IMPORT_SHEET:action(7);break;case M_ABOUT:message("Arderius Office 0.01 - native page, sheet and layout editor.");break;
 }}
static void menu_draw(void){for(size_t i=0;i<menu.count;i++){ArRect r=ar_menu_head(&menu,i);rect(r.x,r.y,r.w,r.h,menu.open==(int)i?ACCENT:HEADER);label(r.x+10,r.y+2,menu.open==(int)i?PAPER:INK,menu.groups[i].label);}if(menu.open<0)return;ArRect p=ar_menu_panel(&menu,win_w);rect(p.x-1,p.y-1,p.w+2,p.h+2,INK);rect(p.x,p.y,p.w,p.h,PAPER);const ArMenuGroup *g=menu.groups+menu.open;for(size_t i=0;i<g->count;i++){ArRect r=ar_menu_row(&menu,win_w,i);int on=enabled(g->items[i].command);if(menu.hover==(int)i&&on)rect(r.x,r.y,r.w,r.h,SELECT);const char *item=g->items[i].label,*shortcut=strstr(item,"  ");unsigned color=on?INK:0x89979E;if(shortcut){size_t n=(size_t)(shortcut-item);txt(r.x+8,r.y+3,color,item,n);label(r.x+r.w-8-(int)strlen(shortcut+2)*8,r.y+3,MUTED,shortcut+2);}else cliptext(r.x+8,r.y+3,color,item,(size_t)(r.w-16)/8);}}
static void picker_msg(const char *s){snprintf(picker_note,sizeof picker_note,"%s",s);}
static const char *picker_suffix(int m){return m==13?".svg":m==12?".lua":m==10||m==11?".ttf|.otf|.ttc|.otc":m==6||m==7?".txt":m==8||m==9?".csv":m==1?IMAGE_FILTER:m==4?".pdf":m==5?".ars":m==2?".arp|.ars":".arp";}
static int picker_save_mode(void){return picker_mode==3||picker_mode==4||picker_mode==7||picker_mode==9||picker_mode==13;}
static int path_exists(const char *p){return ar_fs_exists(p);}
static void picker_open(int which){if(!commit())return;path_ui_reset();inline_edit=place_kind=placing=0;table_focus=0;modal=0;menu.open=menu.hover=-1;picker_mode=which;file_name[0]=overwrite_path[0]=0;
 char folder[AR_FILE_PATH];snprintf(folder,sizeof folder,"%s",browser.folder[0]?browser.folder:home_path);
 if(which==3&&document_path[0]){const char *end=strrchr(document_path,'/');if(end&&end!=document_path){size_t n=(size_t)(end-document_path);memcpy(folder,document_path,n);folder[n]=0;snprintf(file_name,sizeof file_name,"%s",end+1);}}
 if(!file_name[0]&&which==3)snprintf(file_name,sizeof file_name,"%s",model.mode==AR_MODE_WORD?"document.arp":model.mode==AR_MODE_SHEET?"worksheet.arp":model.mode==AR_MODE_VECTOR?"drawing.arp":"studio.arp");if(which==4)snprintf(file_name,sizeof file_name,"%s",model.mode==AR_MODE_WORD?"document.pdf":model.mode==AR_MODE_SHEET?"worksheet.pdf":model.mode==AR_MODE_VECTOR?"drawing.pdf":"office.pdf");
 if(which==13)snprintf(file_name,sizeof file_name,"drawing.svg");if(which==7)snprintf(file_name,sizeof file_name,"document.txt");if(which==9)snprintf(file_name,sizeof file_name,"worksheet.csv");
 if(!ar_file_scan(&browser,folder,picker_suffix(which))&&!ar_file_scan(&browser,"/",picker_suffix(which))){picker_mode=0;message("Directory listing failed. Document kept.");if(save_after_action){pending=save_after_action;save_after_action=0;}return;}picker_msg(which==11?"Navigate to a library folder; Add folder or Enter.":which==10?"Select a TTF, OTF, TTC or OTC file.":picker_save_mode()?"Select writable disk; Save or Enter. F2 clears name.":"Select file; Open or Enter. Double-click opens.");
}
static void save_completed(void){
 dirty=0;message("Document saved.");int next=save_after_action;save_after_action=0;if(next)execute_action(next);
}
static void save_current(void){
 if(!commit())return;
 if(!document_path[0]){picker_open(3);return;}
 if(page_save(&model,document_path))save_completed();
 else{char note[128];snprintf(note,sizeof note,"Save failed. %.114s",ar_io_error());message(note);if(save_after_action){pending=save_after_action;save_after_action=0;}}
}
static void picker_cancel(void){picker_mode=0;overwrite_path[0]=0;save_after_action=0;pending=0;message("Cancelled. Current document kept.");}
static void confirm_cancel(void){pending=0;save_after_action=0;message("Cancelled. Current document kept.");}
static void confirm_choose(int choice){
 int next=pending;if(!next)return;if(choice==3){confirm_cancel();return;}pending=0;
 if(choice==2){execute_action(next);return;}
 if(choice==1){save_after_action=next;save_current();}
}
static ArRect confirm_box(void){return (ArRect){(win_w-460)/2,(win_h-184)/2,460,184};}
static void confirm_draw(void){
 ArRect r=confirm_box();rect(r.x-2,r.y-2,r.w+4,r.h+4,INK);rect(r.x,r.y,r.w,r.h,PAPER);rect(r.x,r.y,r.w,30,HEADER);
 label(r.x+14,r.y+7,INK,"Unsaved changes");
 const char *base=strrchr(document_path,'/');base=base?base+1:document_path;
 cliptext(r.x+16,r.y+43,MUTED,*base?base:"Untitled document",52);
 label(r.x+16,r.y+68,INK,"Save the current document before continuing?");
 label(r.x+16,r.y+91,MUTED,"Discard loses unsaved changes. Cancel stays here.");
 small_button(r.x+16,r.y+128,128,"Save",1);small_button(r.x+166,r.y+128,128,"Discard",0);small_button(r.x+316,r.y+128,128,"Cancel",0);
}
static int confirm_mouse(int x,int y,int press){
 if(!press)return 0;ArRect r=confirm_box();if(y>=r.y+128&&y<r.y+151){if(x>=r.x+16&&x<r.x+144)confirm_choose(1);else if(x>=r.x+166&&x<r.x+294)confirm_choose(2);else if(x>=r.x+316&&x<r.x+444)confirm_choose(3);}return 1;
}
static void confirm_key(unsigned long k){if(k&255)return;unsigned ch=(k>>8)&255,scan=(k>>16)&255;if(scan==1||ch=='c'||ch=='C')confirm_choose(3);else if(scan==28||ch==13||ch=='s'||ch=='S')confirm_choose(1);else if(ch=='d'||ch=='D')confirm_choose(2);}
static void picker_apply(void){
 int which=picker_mode;
#ifdef ARD_LINUX_TYPOGRAPHY
 if(which==11){size_t add=0,skip=0;if(!ar_font_import_folder(browser.folder,&add,&skip)){picker_msg(ar_io_error());return;}char b[100];snprintf(b,sizeof b,"Imported %lu font files; %lu skipped.",(unsigned long)add,(unsigned long)skip);picker_mode=0;font_picker_open();message(b);return;}
#endif
 if(browser.selected>=0&&(size_t)browser.selected<browser.count&&browser.items[browser.selected].dir&&!file_name[0]){if(ar_file_enter(&browser,(size_t)browser.selected))picker_msg("Choose a file.");else picker_msg("Cannot open this folder.");return;}
 char path[AR_FILE_PATH];if(!ar_file_resolve(&browser,file_name,picker_save_mode(),path,sizeof path)){picker_msg(ar_io_error());return;}
 #ifdef ARD_LINUX_TYPOGRAPHY
 if(which==10){if(!ar_font_import(path)){picker_msg(ar_io_error());return;}picker_mode=0;font_picker_open();message("Font imported into user library.");return;}
 #endif
#ifdef ARD_LINUX_LUA
 if(which==12){char note[512];int changed=0;if(!ar_office_macro(&model,&history,story_edit_id?story_edit_id:selected,path,note,sizeof note,&changed)){picker_msg(note);return;}if(changed){dirty=1;free_page_preview();if(model.mode==AR_MODE_WORD||story_edit_id)word_reset();}picker_mode=0;message(note[0]?note:changed?"Lua macro applied (Undo available).":"Lua macro completed.");return;}
#endif
 if(picker_mode==1){uint32_t id;if(!page_import_image(&model,current_page,path,&id)){picker_msg(ar_io_error());return;}barrier();selected=id;layer_view=0;dirty=1;message("Image imported and selected. Move or resize by dragging.");}
 else if(picker_mode==2){if(ar_file_has_suffix(path,".ars")){PageDoc t;page_init(&t);t.mode=AR_MODE_SHEET;if(!office_load(&t.data,path)){page_free(&t);picker_msg(ar_io_error());return;}page_free(&model);model=t;document_path[0]=0;}
 else{if(!page_load(&model,path)){picker_msg(ar_io_error());return;}snprintf(document_path,sizeof document_path,"%s",path);}
 barrier();reset_selection();activate_document();dirty=0;message(model.mode==AR_MODE_WORD?"Word document opened.":model.mode==AR_MODE_SHEET?"Spreadsheet opened.":model.mode==AR_MODE_VECTOR?"Vector drawing opened.":"DTP layout opened.");}
 else if(picker_mode==3){if(path_exists(path)&&strcmp(path,document_path)&&strcmp(path,overwrite_path)){snprintf(overwrite_path,sizeof overwrite_path,"%s",path);picker_msg("File exists. Save again to replace it with backup.");return;}if(!page_save(&model,path)){picker_msg(ar_io_error());return;}snprintf(document_path,sizeof document_path,"%s",path);dirty=0;message("Document saved.");}
 else if(picker_mode==4){if(path_exists(path)){picker_msg("PDF exists. Choose a new name; original is protected.");return;}if(!page_pdf(&model,path)){picker_msg(ar_io_error());return;}message("PDF exported.");}
 else if(picker_mode==13){if(path_exists(path)||!page_svg(&model,path)){picker_msg("SVG export failed or file already exists.");return;}message("Vector SVG exported.");}
 else if(picker_mode==6){char *text=ar_text_load(path);if(!text){picker_msg(ar_io_error());return;}PageDoc t;page_init(&t);if(!page_new(&t,AR_MODE_WORD)||!page_set_text(&t,page_word(&t)->id,text)){free(text);page_free(&t);picker_msg("Cannot allocate imported document.");return;}free(text);page_free(&model);model=t;barrier();reset_selection();activate_document();document_path[0]=0;dirty=1;message("Plain text imported. Save as a native document.");}
 else if(picker_mode==7){Frame *f=page_word(&model);if(!f||path_exists(path)||!ar_text_export(page_text(&model,f),path)){picker_msg("Text export failed or file already exists.");return;}message("Plain text exported.");}
 else if(picker_mode==8){PageDoc t;page_init(&t);if(!page_new(&t,AR_MODE_SHEET)||!ar_csv_load(&t.data.sheet,path)){page_free(&t);picker_msg(ar_io_error());return;}page_free(&model);model=t;barrier();reset_selection();activate_document();document_path[0]=0;dirty=1;message("CSV imported. Save as a native worksheet.");}
 else if(picker_mode==9){if(path_exists(path)||!ar_csv_export(&doc.sheet,path)){picker_msg("CSV export failed or file already exists.");return;}message("CSV values exported.");}
 else if(picker_mode==5){if(!office_load(&doc,path)){picker_msg(ar_io_error());return;}barrier();dirty=1;row=col=top=left=0;message("Worksheet imported.");}
 picker_mode=0;overwrite_path[0]=0;pending=0;if(which==3)save_completed();
}
static ArRect picker_box(void){return (ArRect){50,90,win_w-100,win_h-150};}
static int list_top(ArRect r){return r.y+68;}
static int list_bottom(ArRect r){return r.y+r.h-120;}
static size_t list_rows(ArRect r){int n=(list_bottom(r)-list_top(r))/21;return n>0?(size_t)n:1;}
static void picker_draw(void){
 ArRect r=picker_box();int l=r.x+12,rr=r.x+r.w-12,b=r.y+r.h;const char *title_text=picker_mode==13?"Export SVG":picker_mode==12?"Run Lua Macro":picker_mode==10?"Import Font":picker_mode==11?"Import Font Folder":picker_mode==6?"Import Text":picker_mode==7?"Export Text":picker_mode==8?"Import CSV":picker_mode==9?"Export CSV Values":picker_mode==1?IMAGE_PICKER_LABEL:picker_mode==2?"Open Document":picker_mode==3?"Save Document":picker_mode==4?"Export PDF":"Import Worksheet";
 rect(r.x-2,r.y-2,r.w+4,r.h+4,INK);rect(r.x,r.y,r.w,r.h,PAPER);rect(r.x,r.y,r.w,27,HEADER);label(l,r.y+5,INK,title_text);
 small_button(l,r.y+33,46,"Up",0);small_button(l+50,r.y+33,56,"Disks",0);small_button(l+110,r.y+33,56,"Home",0);small_button(rr-45,r.y+33,45,"Next",0);small_button(rr-94,r.y+33,45,"Prev",0);cliptext(l+174,r.y+38,MUTED,browser.folder,(size_t)(rr-l-280)/8);
 int top=list_top(r),bottom=list_bottom(r);rect(l,top,rr-l,bottom-top,0xEDF2F3);size_t rows=list_rows(r);for(size_t i=0;i<rows&&browser.first+i<browser.count;i++){size_t j=browser.first+i;ArFileEntry *e=browser.items+j;int y=top+(int)i*21;rect(l+1,y,rr-l-2,20,browser.selected==(int)j?SELECT:PAPER);label(l+5,y+2,e->dir?ACCENT:MUTED,e->dir?"DIR":"FILE");cliptext(l+50,y+2,INK,e->name,(size_t)(rr-l-60)/8);}
 char count[48];snprintf(count,sizeof count,"%lu item(s) - %s",(unsigned long)browser.count,picker_suffix(picker_mode));cliptext(l,b-116,MUTED,count,40);
 label(l,b-91,INK,"Name");rect(l+50,b-96,rr-l-50,25,SELECT);size_t n=strlen(file_name),max=(size_t)(rr-l-65)/8;cliptext(l+56,b-92,INK,file_name+(n>max?n-max:0),max);
 small_button(l,b-58,100,picker_mode==11?"Add folder":picker_mode==10?"Import":picker_save_mode()?"Save":"Open",1);small_button(l+106,b-58,100,"Cancel",0);rect(l,b-29,rr-l,25,0xF1E3DB);cliptext(l+4,b-24,WARN,picker_note,(size_t)(rr-l-8)/8);
}
static void picker_folder(const char *path){if(ar_file_scan(&browser,path,picker_suffix(picker_mode))){if(!picker_save_mode())file_name[0]=0;overwrite_path[0]=0;picker_msg("Choose a file.");}else picker_msg("Cannot open folder.");}
static void picker_select(size_t i,int open){if(i>=browser.count)return;ArFileEntry *e=browser.items+i;if(e->dir){if(!ar_file_enter(&browser,i))picker_msg("Cannot open folder.");else {if(!picker_save_mode())file_name[0]=0;overwrite_path[0]=0;}return;}browser.selected=(int)i;snprintf(file_name,sizeof file_name,"%s",e->name);overwrite_path[0]=0;if(open&&!picker_save_mode()&&picker_mode!=11)picker_apply();}
static int picker_mouse(int x,int y,int press,int dbl){if(!press)return 0;ArRect r=picker_box();int l=r.x+12,rr=r.x+r.w-12,b=r.y+r.h;size_t n=list_rows(r);
 if(y>=r.y+33&&y<r.y+56){if(x>=l&&x<l+46){if(ar_file_up(&browser)){if(!picker_save_mode())file_name[0]=0;overwrite_path[0]=0;}else picker_msg("Cannot open parent folder.");}else if(x>=l+50&&x<l+106)picker_folder("/");else if(x>=l+110&&x<l+166)picker_folder(home_path);else if(x>=rr-94&&x<rr-49){browser.first=browser.first>n?browser.first-n:0;}else if(x>=rr-45&&x<rr){if(browser.first+n<browser.count)browser.first+=n;}return 1;}
 if(x>=l&&x<rr&&y>=list_top(r)&&y<list_top(r)+(int)n*21){picker_select(browser.first+(size_t)(y-list_top(r))/21,dbl);return 1;}
 if(y>=b-58&&y<b-35){if(x>=l&&x<l+100)picker_apply();else if(x>=l+106&&x<l+206)picker_cancel();}return 1;
}
static void picker_key(unsigned long k){if(k&255)return;unsigned ch=(k>>8)&255,scan=(k>>16)&255;size_t n=strlen(file_name);if(scan==1){picker_cancel();return;}if(scan==28||ch==13){picker_apply();return;}if(scan==60){file_name[0]=0;overwrite_path[0]=0;return;}if(scan==14||ch==8){if(n)file_name[n-1]=0;overwrite_path[0]=0;return;}if(ch>=32&&ch<=126&&n+1<sizeof file_name){file_name[n]=(char)ch;file_name[n+1]=0;overwrite_path[0]=0;}}
static void ui_overlay(void){
#ifdef ARD_LINUX_DATABASE
 if(office_db_dialog){office_db_dialog_draw();return;}
#endif
 if(picker_mode)picker_draw();else if(tool_dialog)pro_draw();else if(!modal){menu_draw();if(pending)confirm_draw();else if(menu.open<0)ar_tool_tip(rect,cliptext,win_w);}}
static int ui_dispatch_mouse(void){
 if(TOO_SMALL)return 0;ui_pos=_ksys1(SF_MOUSE_GET,SSF_WINDOW_POSITION);ui_event=_ksys1(SF_MOUSE_GET,SSF_BUTTON_EXT);
 int left=!!(_ksys1(SF_MOUSE_GET,2)&1)||!!(ui_event&1);if(left&&!mouse_was_left)ui_event|=1UL<<8;if(!left&&mouse_was_left)ui_event|=1UL<<16;if(left)ui_event|=1;mouse_was_left=left;
 int x=(int16_t)(ui_pos>>16),y=(int16_t)ui_pos,press=!!(ui_event&(1UL<<8)),cmd=0;
 if(office_drag_owner){
  ar_ws_drag_update(&office_dock_drag,office_drag_owner,x,OFFICE_DOCK_MIN,OFFICE_DOCK_MAX);
  if(!left){ar_ws_drag_end(&office_dock_drag,office_drag_owner,0);office_drag_owner=NULL;message("Palette width changed.");}
  return 1;
 }
 #ifdef ARD_LINUX_DATABASE
 if(office_db_dialog)return office_db_dialog_mouse(x,y,press);
#endif
 if(picker_mode)return picker_mouse(x,y,press,!!(ui_event&(1UL<<24)));
 if(tool_dialog)return pro_mouse(x,y,press);
 if(pending)return confirm_mouse(x,y,press);
 if(!modal&&!dragging&&!placing&&!pen_drag&&!node_drag){int was=menu.open>=0,changed=ar_menu_mouse(&menu,win_w,x,y,press,enabled,&cmd);if(cmd)run_menu(cmd);if(changed||was||menu.open>=0)return changed;}
 if(has_doc&&press&&!modal&&!dragging&&!placing&&!pen_drag&&!node_drag&&!word_drag&&!sheet_drag&&(!ar_graphics_mode(model.mode)||page_mode||story_edit_id)){
  ArWorkspace *w=office_workspace();int boundary=office_dock_x(w),top=is_word_view()?110:94;
  if(office_right(w)&&x>=boundary-6&&x<boundary&&y>=top&&y<win_h-66){
   if(left&&ar_ws_drag_begin(&office_dock_drag,w,AR_WS_RIGHT,x,office_right(w)))office_drag_owner=w;
   return 1;
  }
 }
 int handled=!has_doc?home_mouse():(model.mode==AR_MODE_WORD||story_edit_id)?word_mouse():page_mode?page_mouse():mouse();
 if(!left&&!press&&has_doc&&((y>=52&&y<110)||ar_tool_hover.tip))return 1;
 return handled;
}

static void draw_home(void){if(!start_draw())return;rect(8,28,win_w-20,22,HEADER);label(30,76,INK,"Arderius Office");label(30,103,MUTED,"Choose a workspace");
 int w=(win_w-94)/4;if(w>300)w=300;int x=(win_w-(4*w+36))/2;
 const char *names[]={"Word Processor","Spreadsheet","DTP / Page Layout","Vector Drawing"};
 const char *desc[]={"Write and edit text","Cells and formulas","Compose mixed objects","Draw and edit shapes"};
 for(int i=0;i<4;i++){int xx=x+i*(w+12);rect(xx,145,w,145,PAPER);rect(xx,145,w,4,ACCENT);label(xx+12,165,INK,names[i]);cliptext(xx+12,196,MUTED,desc[i],(size_t)(w-20)/8);
 if(i==0){for(int j=0;j<4;j++)rect(xx+16,224+j*11,w-48-j*8,3,EDGE);}
 else if(i==1){for(int j=0;j<5;j++)rect(xx+16,222+j*11,w-32,1,EDGE);for(int j=0;j<5;j++)rect(xx+16+j*(w-32)/4,222,1,45,EDGE);}
 else if(i==3){rect(xx+20,228,w/3,33,ACCENT);rect(xx+w/2,222,w/3,45,0xC87961);}else{rect(xx+17,222,w-35,45,HEADER);rect(xx+22,227,(w-50)/2,12,ACCENT);rect(xx+22,243,(w-50)/2,19,EDGE);rect(xx+w/2+5,227,(w-50)/2,35,0xC5DCD7);}
 }
 small_button(35,318,160,"Open document...",0);small_button(35,350,160,"Load DTP demo",0);
 rect(8,STATUS_Y,win_w-20,1,EDGE);cliptext(12,STATUS_Y+9,MUTED,status,(size_t)(win_w-40)/8);ui_overlay();_ksys1(SF_REDRAW,SSF_END_DRAW);
}
static int home_mouse(void){if(!(ui_event&(1UL<<8)))return 0;int x=(int16_t)(ui_pos>>16),y=(int16_t)ui_pos;int w=(win_w-94)/4;if(w>300)w=300;int left=(win_w-(4*w+36))/2;
 if(y>=145&&y<290){for(int i=0;i<4;i++){int xx=left+i*(w+12);if(x>=xx&&x<xx+w){action(i==0?22:i==1?23:i==2?21:24);return 1;}}}
 if(x>=35&&x<195){if(y>=318&&y<341){action(3);return 1;}if(y>=350&&y<373){action(1);return 1;}}return 0;}
