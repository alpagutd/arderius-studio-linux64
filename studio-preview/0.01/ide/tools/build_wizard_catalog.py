#!/usr/bin/env python3
"""Creates a versioned SQLite catalog and the derived read-only fallback."""
from pathlib import Path
import sqlite3, sys, unicodedata
out=Path(sys.argv[1]); out.mkdir(parents=True,exist_ok=True)
dbfile=out/'catalog.db'
if dbfile.exists(): raise SystemExit('Catalog output already exists')
db=sqlite3.connect(dbfile)
db.executescript("""
PRAGMA foreign_keys=ON;
PRAGMA user_version=1;
CREATE TABLE category(id INTEGER PRIMARY KEY,name TEXT NOT NULL,hint TEXT NOT NULL,palette INTEGER NOT NULL,layout INTEGER NOT NULL);
CREATE TABLE palette(id INTEGER PRIMARY KEY,name TEXT NOT NULL,background INTEGER NOT NULL,accent INTEGER NOT NULL,button INTEGER NOT NULL,text INTEGER NOT NULL);
CREATE TABLE layout(id INTEGER PRIMARY KEY,name TEXT NOT NULL,hint TEXT NOT NULL);
CREATE TABLE recipe(category INTEGER NOT NULL REFERENCES category(id),ordinal INTEGER NOT NULL,kind INTEGER NOT NULL,ident TEXT NOT NULL,caption TEXT NOT NULL,x INTEGER NOT NULL,y INTEGER NOT NULL,w INTEGER NOT NULL,h INTEGER NOT NULL,optional INTEGER NOT NULL,PRIMARY KEY(category,ordinal));
CREATE TABLE data_schema(category INTEGER PRIMARY KEY REFERENCES category(id),table_name TEXT NOT NULL,title TEXT NOT NULL);
CREATE TABLE data_field(category INTEGER NOT NULL REFERENCES data_schema(category),ordinal INTEGER NOT NULL,ident TEXT NOT NULL,label TEXT NOT NULL,type INTEGER NOT NULL CHECK(type IN(0,1)),PRIMARY KEY(category,ordinal));
CREATE TABLE intent(kind TEXT NOT NULL,target INTEGER NOT NULL,phrase TEXT NOT NULL,weight INTEGER NOT NULL,PRIMARY KEY(kind,target,phrase));
CREATE TABLE locale(id TEXT PRIMARY KEY,name TEXT NOT NULL);
CREATE TABLE programming_language(id INTEGER PRIMARY KEY,name TEXT NOT NULL,extension TEXT NOT NULL,template_directory TEXT NOT NULL,execution TEXT NOT NULL);
CREATE TABLE translation(locale TEXT NOT NULL REFERENCES locale(id),kind TEXT NOT NULL,target INTEGER NOT NULL,label TEXT NOT NULL,hint TEXT NOT NULL,display_label TEXT NOT NULL,display_hint TEXT NOT NULL,PRIMARY KEY(locale,kind,target));
""")
palettes=[
(1,'Red / Blue',0xF8FAFE,0xB5434B,0xD8E4F5,0x202838),
(2,'Blue / Gray',0xF5F7FA,0x496C9E,0xE0E8F1,0x202830),
(3,'Green / White',0xF8FCF8,0x448761,0xD8EDDF,0x183825),
(4,'Dark',0x252A33,0x768FCC,0x3D506C,0xF1F3FA),
(5,'System',0xFFFFFF,0x3879B9,0xE8E8E8,0x202020)]
db.executemany('INSERT INTO palette VALUES(?,?,?,?,?,?)',palettes)
layouts=[(1,'Form + List','Fields, actions and a list or display'),
(2,'Compact Form','Only required controls'),(3,'Wide Dashboard','Wider version of the form'),
(4,'Empty Canvas','Form only; place controls yourself')]
db.executemany('INSERT INTO layout VALUES(?,?,?)',layouts)
# title, explanation, palette, layout, field captions, action captions, display, aliases
categories=[
('Accounting','Customer and invoice starter',1,1,['Customer','Invoice No.','Amount','Date'],['Save','Calculate','Cancel'],'Invoices','muhasebe,accounting,account,finance,finans'),
('Inventory','Item and stock starter',3,1,['Item Code','Item Name','Quantity','Warehouse'],['Add','Update','Search'],'Stock Items','stok,inventory,stock,warehouse,depo'),
('Sales','Order and sales starter',1,1,['Customer','Product','Quantity','Price'],['Add Order','Total','Cancel'],'Orders','satis,sales,order,siparis'),
('Invoicing','Billing document starter',2,1,['Invoice No.','Customer','Subtotal','Tax'],['Calculate','Save','Print'],'Invoice Lines','fatura,invoice,billing'),
('CRM','Contact and activity starter',2,1,['Name','Company','Phone','Email'],['Add Contact','Find','Update'],'Contacts','crm,musteri,contact,customer'),
('Personnel','Employee record starter',2,1,['Employee','Department','Role','Start Date'],['Add','Update','Find'],'Employees','personel,employee,hr,insan kaynaklari'),
('Library','Book and loan starter',3,1,['Book Title','Author','Member','Loan Date'],['Borrow','Return','Search'],'Books','kutuphane,library,book,kitap'),
('Education','Course and student starter',3,1,['Student','Course','Teacher','Term'],['Add','Evaluate','Save'],'Courses','egitim,education,course,ders'),
('Quiz','Question and score starter',1,1,['Question','Answer A','Answer B','Answer C'],['Check','Next','Reset'],'Results','sinav,quiz,test,exam'),
('Game','Game menu and status starter',4,3,['Player','Level'],['Start','Pause','Reset'],'Game Area','oyun,game,arcade'),
('Calculator','Numeric input and result starter',2,2,['Value A','Value B'],['Add','Subtract','Reset'],None,'hesaplama,calculator,calculate,hesap makinesi'),
('Data Editor','Record editing starter',2,1,['Record ID','Field Name','Value','Filter'],['Insert','Update','Delete'],'Records','veri,data editor,database,veritabani'),
('Reporting','Filter and report starter',2,3,['Report','From Date','To Date','Filter'],['Generate','Export','Clear'],'Report View','rapor,report,reporting'),
('Media','Media selection starter',4,1,['File','Playlist'],['Play','Stop','Next'],'Media List','medya,media,audio,video'),
('Drawing','Drawing canvas starter',5,3,['Width','Height'],['Draw','Clear','Save'],'Canvas','cizim,drawing,paint,graphic'),
('Network Tools','Connection and log starter',4,1,['Host','Port','Request','Timeout'],['Connect','Send','Close'],'Connection Log','ag,network,server,tcp'),
('System Tools','System command starter',4,1,['Target','Option'],['Inspect','Execute','Refresh'],'Output','sistem,system,utility,tools'),
('General Application','Flexible application starter',5,2,['Name','Value'],['Apply','Reset','Close'],None,'genel,generic,general,application')]
for cid,(name,hint,palette,layout,fields,actions,display,aliases) in enumerate(categories,1):
    db.execute('INSERT INTO category VALUES(?,?,?,?,?)',(cid,name,hint,palette,layout))
    rows=[]
    def add(kind,ident,caption,x,y,w,h,optional=0):
        rows.append((cid,len(rows)+1,kind,ident,caption,x,y,w,h,optional))
    for i,caption in enumerate(fields):
        x=12+(i%2)*204;y=12+(i//2)*53
        add(1,f'Label{i+1}',caption,x,y,194,16)
        add(2,f'Input{i+1}','',x,y+19,194,26)
    y=12+((len(fields)+1)//2)*53
    for i,caption in enumerate(actions):
        add(0,f'Action{i+1}',caption,12+i*136,y,126,28)
    if display:
        # Panel for canvas or game area; memo for log/report; list otherwise.
        kind=7 if display in ('Canvas','Game Area') else 8 if display in ('Report View','Connection Log','Output') else 5
        add(1,'DisplayLabel',display,12,y+40,396,16,1)
        add(kind,'Display','',12,y+60,396,92,1)
    db.executemany('INSERT INTO recipe VALUES(?,?,?,?,?,?,?,?,?,?)',rows)
    for a in aliases.split(','):
        db.execute('INSERT INTO intent VALUES(?,?,?,?)',('C',cid,a,10+len(a)))
# User-data profiles. Types: 0 = TEXT, 1 = INTEGER. Money uses minor units.
data_profiles=[
(1,"invoices","Accounting", [("customer","Customer",0),("invoice_no","Invoice No.",0),("amount_cents","Amount (cents)",1),("date","Date",0)]),
(2,"inventory","Inventory", [("item_code","Item Code",0),("item_name","Item Name",0),("quantity","Quantity",1),("warehouse","Warehouse",0)]),
(3,"sales","Sales", [("customer","Customer",0),("product","Product",0),("quantity","Quantity",1),("price_cents","Price (cents)",1)]),
(4,"billing","Invoicing", [("invoice_no","Invoice No.",0),("customer","Customer",0),("subtotal_cents","Subtotal (cents)",1),("tax_cents","Tax (cents)",1)]),
(5,"contacts","CRM", [("name","Name",0),("company","Company",0),("phone","Phone",0),("email","Email",0)]),
(6,"employees","Personnel", [("employee","Employee",0),("department","Department",0),("role","Role",0),("start_date","Start Date",0)]),
(7,"books","Library", [("title","Book Title",0),("author","Author",0),("member","Loan Member",0),("loan_date","Loan Date",0)]),
(8,"courses","Education", [("student","Student",0),("course","Course",0),("teacher","Teacher",0),("term","Term",0)]),
(12,"records","Data Editor", [("name","Field Name",0),("value","Value",0),("note","Note",0)]),
(13,"reports","Reporting", [("name","Report",0),("from_date","From Date",0),("to_date","To Date",0),("note","Note",0)]),
(18,"entries","General Application", [("name","Name",0),("value","Value",0)])]
for cid,t,title,fields in data_profiles:
    db.execute("INSERT INTO data_schema VALUES(?,?,?)",(cid,t,title))
    db.executemany("INSERT INTO data_field VALUES(?,?,?,?,?)",[(cid,i+1,*f) for i,f in enumerate(fields)])
for pid, aliases in [(1,'red blue,kirmizi mavi'),(2,'blue gray,mavi gri'),(3,'green white,yesil beyaz'),(4,'dark,koyu'),(5,'system theme,sistem temasi')]:
    for a in aliases.split(','): db.execute('INSERT INTO intent VALUES(?,?,?,?)',('P',pid,a,10+len(a)))
for lid,aliases in [(1,'form list,form tablo'),(2,'compact,tek form'),(3,'dashboard,wide dashboard,genis panel'),(4,'empty,blank,bos tuval')]:
    for a in aliases.split(','): db.execute('INSERT INTO intent VALUES(?,?,?,?)',('L',lid,a,10+len(a)))
# UI locale and source language are deliberately independent.
db.executemany("INSERT INTO locale VALUES(?,?)",[("en_US","English"),("tr_TR","Türkçe")])
db.executemany("INSERT INTO programming_language VALUES(?,?,?,?,?)",[
    (0,"Pascal","pas","pascal","external"),(1,"C","c","c","external"),(2,"Lua","lua","lua","embedded")])
tr_categories=[
("Muhasebe","Müşteri ve fatura başlangıcı"),("Stok Yönetimi","Ürün ve stok kayıtları"),
("Satış","Sipariş ve satış başlangıcı"),("Faturalama","Fatura belgesi başlangıcı"),
("Müşteri Yönetimi","İletişim ve etkinlik kayıtları"),("Personel","Çalışan kayıtları"),
("Kütüphane","Kitap ve ödünç kayıtları"),("Eğitim","Ders ve öğrenci kayıtları"),
("Sınav","Soru ve sonuç başlangıcı"),("Oyun","Oyun menüsü ve durum alanı"),
("Hesaplama","Sayısal giriş ve sonuç"),("Veri Editörü","Kayıt düzenleme başlangıcı"),
("Raporlama","Filtre ve rapor başlangıcı"),("Medya","Medya seçimi"),
("Çizim","Çizim alanı başlangıcı"),("Ağ Araçları","Bağlantı ve kayıt alanı"),
("Sistem Araçları","Sistem komutu başlangıcı"),("Genel Uygulama","Esnek başlangıç formu")]
tr_palettes=[("Kırmızı / Mavi",""),("Mavi / Gri",""),("Yeşil / Beyaz",""),("Koyu Tema",""),("Sistem","")]
tr_layouts=[("Form + Liste","Alanlar, düğmeler ve liste"),("Kompakt Form","Gerekli bileşenler"),
("Geniş Panel","Daha geniş form"),("Boş Tuval","Bileşenleri kendiniz ekleyin")]
def display_ascii(s):
    return unicodedata.normalize("NFKD",s.replace("ı","i")).encode("ascii","ignore").decode("ascii")
for kind,entries in [("C",tr_categories),("P",tr_palettes),("L",tr_layouts)]:
    for i,(label,hint) in enumerate(entries,1):
        db.execute("INSERT INTO translation VALUES(?,?,?,?,?,?,?)",("tr_TR",kind,i,label,hint,display_ascii(label),display_ascii(hint)))
db.commit()
assert db.execute('PRAGMA integrity_check').fetchone()[0]=='ok'
assert db.execute('SELECT COUNT(*) FROM category').fetchone()[0]==18
assert db.execute('SELECT COUNT(*) FROM data_schema').fetchone()[0]==11
# The pack is a generated projection, not a second editable catalog.
with (out/'catalog.pack').open('w',encoding='ascii',newline='\n') as f:
    f.write('ACW1\n')
    for tag,query in [('C','SELECT * FROM category ORDER BY id'),('P','SELECT * FROM palette ORDER BY id'),('L','SELECT * FROM layout ORDER BY id'),('R','SELECT * FROM recipe ORDER BY category,ordinal'),('A','SELECT * FROM intent ORDER BY kind,target,phrase'),('T','SELECT locale,kind,target,display_label,display_hint FROM translation ORDER BY locale,kind,target')]:
        for row in db.execute(query):
            fields=[tag]+[str(v) for v in row]
            assert all('|' not in v and '\n' not in v for v in fields)
            f.write('|'.join(fields)+'\n')
db.close()
print('PASS: 18 categories, SQL integrity, themes, layouts, recipes, intent rules')
