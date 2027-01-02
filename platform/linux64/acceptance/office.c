/* A realistic, fictional workshop inventory and inspection report. The
 * native Office application opens, edits and exports these actual documents. */
#include "app/page.h"
#include "app/export.h"
#include "app/office_tools.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static const char *items[]={"Bearings","Belts","Filters","Seals","Bolts","Grease"};
static const unsigned qty[]={12,8,15,24,50,6},price[]={35,42,18,9,2,25};
static double total(void){double s=0;for(unsigned i=0;i<6;i++)s+=qty[i]*price[i];return s;}
static void inventory(PageDoc *d){
    Sheet *s=&d->data.sheet;
    const char *header[]={"Part","Quantity","Unit cost","Value"};
    for(unsigned j=0;j<4;j++)assert(sheet_set(s,0,j,header[j]));
    for(unsigned i=0;i<6;i++){
        char b[64];assert(sheet_set(s,i+1,0,items[i]));
        snprintf(b,sizeof b,"%u",qty[i]);assert(sheet_set(s,i+1,1,b));
        snprintf(b,sizeof b,"%u",price[i]);assert(sheet_set(s,i+1,2,b));
        snprintf(b,sizeof b,"=B%u*C%u",i+2,i+2);assert(sheet_set(s,i+1,3,b));
    }
    assert(sheet_set(s,7,0,"TOTAL"));
    assert(sheet_set(s,7,3,"=SUM(D2:D7)"));
    assert(sheet_set(s,8,0,"VAT"));
    assert(sheet_set(s,8,3,"=D8*0.2"));
    assert(sheet_set(s,9,0,"Payable"));
    assert(sheet_set(s,9,3,"=D8+D9"));
    assert(sheet_value(s,7,3).type==SV_NUMBER&&sheet_value(s,7,3).number==total());
}
static uint32_t text(PageDoc *d,unsigned p,ArRect r,const char *s){
    Frame *f=page_add(d,p,F_TEXT,r);assert(f);
    uint32_t id=f->id;assert(page_set_text(d,id,s));return id;
}
static void make_word(void){
    PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_WORD));
    char report[8192];size_t n=0;
    n+=(size_t)snprintf(report+n,sizeof report-n,
        "WORKSHOP INVENTORY AND SAFETY REPORT\n31 December 2026\n"
        "Prepared for a fictional maintenance workshop.\nInternational supplier note: Café İstanbul.\n\n"
        "Executive summary\nThe winter stock audit identifies six spare-part categories. "
        "Current inventory is valued at %.2f currency units before tax.\n\n",total());
    const char *sections[]={
        "Inspect bearing housings for wear. Record the asset identifier and the date of inspection.",
        "Check belt tension with the equipment powered off. Replace worn belts before operation.",
        "Review filter replacement intervals against equipment service records.",
        "Verify seal compatibility with the approved operating fluids and temperature.",
        "Count fasteners against the stock ledger. Separate damaged parts from usable stock.",
        "Label lubricant containers and retain the product safety information."};
    for(unsigned i=0;i<6;i++){
        n+=(size_t)snprintf(report+n,sizeof report-n,"Section %u: %s\n"
           "Stock count: %u. Unit cost: %u. Total stock value: %u.\n"
           "%s\n"
           "Action: record the inspection, reconcile the purchase order, and assign a follow-up owner. "
           "The supervisor reviews the completed record before closing the work order.\n\n",
           i+1,items[i],qty[i],price[i],qty[i]*price[i],sections[i]);
        assert(n<sizeof report);
    }
    n+=(size_t)snprintf(report+n,sizeof report-n,"Approval\nThe workshop supervisor must verify every item against the signed stock list.\nEND OF REPORT.");
    assert(n<sizeof report);
    Frame *f=page_word(&d);assert(f&&page_set_text(&d,f->id,report));
    assert(page_save(&d,"inspection.arp"));
    page_free(&d);
}
static const char csv_label[]="Bin, \"Çınar\"\nShelf 2";
static void make_sheet(void){
    PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_SHEET));inventory(&d);
    d.data.chart_row=1;d.data.chart_col=3;
    assert(sheet_set(&d.data.sheet,11,0,"Café"));
    assert(sheet_set(&d.data.sheet,11,1,csv_label));
    assert(sheet_set(&d.data.sheet,11,3,"boxed"));
    assert(page_save(&d,"inventory.arp"));page_free(&d);
}
static void make_dtp(void){
    PageDoc d;page_init(&d);assert(page_new(&d,AR_MODE_DTP));inventory(&d);
    d.page_count=2;
    uint32_t heading=text(&d,0,(ArRect){20,16,520,44},"WORKSHOP STOCK SUMMARY");
    page_find(&d,heading)->style=(ArTextStyle){0x245B79,2,1,AR_TEXT_LEFT};
    text(&d,0,(ArRect){20,66,520,42},"31 December 2026 | Inventory report | Café İstanbul");
    Frame *table=page_add(&d,0,F_TABLE,(ArRect){20,120,300,244});assert(table);table->row=0;table->col=0;
    Frame *chart=page_add(&d,0,F_CHART,(ArRect){330,120,210,244});assert(chart);chart->row=1;chart->col=3;
    text(&d,1,(ArRect){20,20,520,44},"INSPECTION AND FOLLOW-UP");
    text(&d,1,(ArRect){20,79,520,240},"Reconcile the inventory with supplier invoices.\n"
        "Inspect bearings, belts and filters before scheduled maintenance.\n"
        "Verify every replacement against the asset register.\n"
        "Supervisor approval is required before the stock order is released.");
    uint32_t image;assert(page_import_image(&d,1,"workshop.bmp",&image));
    Frame *im=page_find(&d,image);assert(im);im->transform.rect=(ArRect){350,220,185,130};
    assert(page_save(&d,"stock-layout.arp"));page_free(&d);
}
static void verify(void){
    PageDoc d;page_init(&d);
    assert(page_load(&d,"inspection.arp")&&d.mode==AR_MODE_WORD);
    assert(strstr(page_text(&d,page_word(&d)),"Reviewed by workshop supervisor."));
    assert(strstr(page_text(&d,page_word(&d)),"Prepared for a maintenance workshop.")&&!strstr(page_text(&d,page_word(&d)),"fictional maintenance workshop"));
    assert(strstr(page_text(&d,page_word(&d)),"END OF REPORT."));
    page_free(&d);page_init(&d);
    assert(page_load(&d,"inventory.arp")&&d.mode==AR_MODE_SHEET);
    assert(sheet_value(&d.data.sheet,1,1).number==20);
    assert(sheet_value(&d.data.sheet,1,3).number==700);
    assert(!strcmp(sheet_input(&d.data.sheet,1,4),"=B3*$C$2")&&sheet_value(&d.data.sheet,1,4).number==280);
    assert(!strcmp(sheet_input(&d.data.sheet,2,4),"=B4*$C$2")&&sheet_value(&d.data.sheet,2,4).number==525);
    assert(sheet_value(&d.data.sheet,1,5).number==1);
    assert(fabs(sheet_value(&d.data.sheet,7,3).number-(total()+8*35))<1e-8);
    assert(fabs(sheet_value(&d.data.sheet,9,3).number-(total()+8*35)*1.2)<1e-8);
    /* Import the actual values export. C12 must stay empty and D12 aligned. */
    assert(ar_csv_load(&d.data.sheet,"inventory-reviewed.csv"));
    assert(!strcmp(sheet_input(&d.data.sheet,11,0),"Café"));
    assert(!strcmp(sheet_input(&d.data.sheet,11,1),csv_label));
    assert(!*sheet_input(&d.data.sheet,11,2));
    assert(!strcmp(sheet_input(&d.data.sheet,11,3),"boxed"));
    assert(!strcmp(sheet_input(&d.data.sheet,1,5),"1"));
    page_free(&d);page_init(&d);
    assert(page_load(&d,"stock-layout.arp")&&d.mode==AR_MODE_DTP&&d.page_count==2);
    unsigned images=0,charts=0,tables=0;
    for(size_t i=0;i<d.count;i++){images+=d.frames[i].kind==F_IMAGE;charts+=d.frames[i].kind==F_CHART;tables+=d.frames[i].kind==F_TABLE;}
    assert(images==1&&charts==1&&tables==1);page_free(&d);
    puts("PASS: independently reopened native Office documents, revised report and recalculated inventory");
}
int main(int argc,char **argv){
    if(argc==2&&!strcmp(argv[1],"verify"))verify();
    else {make_word();make_sheet();make_dtp();puts("PASS: created native inspection report, stock workbook, two-page illustrated inventory layout");}
    return 0;
}
