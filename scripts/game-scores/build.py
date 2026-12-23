# NeoBandit: adds a 0-100 "score" to libretro-db.sqlite (see fetch.sh). Fame (number of Wikipedia
# articles) blended with review scores; regional versions share a score (same title or Nintendo game code).
import csv, re, sqlite3, unicodedata, sys, collections, statistics, json
DB=sys.argv[1]; WRITE=len(sys.argv)>2 and sys.argv[2]=='write'
Q=lambda u: u.rsplit('/',1)[-1] if u else ''
PLAT={'Q172742':['nes'],'Q135321':['nes'],'Q183259':['snes'],'Q10676':['md'],'Q186437':['gb'],'Q203992':['gbc'],
'Q188642':['gba'],'Q184839':['n64'],'Q10677':['psx'],'Q170325':['psp'],'Q170323':['nds'],'Q203597':['3ds'],
'Q209868':['sms'],'Q751719':['gg'],'Q1063978':['sega32x'],'Q1047516':['scd'],'Q1136956':['sg1000'],'Q184198':['dreamcast'],
'Q1057377':['pce'],'Q202375':['pce'],'Q206261':['atari2600'],'Q743222':['atari5200'],'Q753600':['atari7800'],'Q753657':['lynx'],
'Q1046862':['colecovision'],'Q1061441':['intellivision'],'Q767631':['vectrex'],'Q164651':['virtualboy'],'Q1065792':['ws'],
'Q1048035':['wsc'],'Q939881':['ngp'],'Q1977455':['ngc'],'Q1759168':['pokemini'],'Q2703883':['neogeocd'],
'Q192851':['fbneo','mame2003plus'],'Q1054350':['fbneo','mame2003plus']}
# GB games often listed under GB only but dumped as GBC-compatible, and vice versa
ALSO={'gb':['gbc'],'gbc':['gb'],'ws':['wsc'],'wsc':['ws'],'ngp':['ngc'],'ngc':['ngp']}
ROMAN={'ii':'2','iii':'3','iv':'4','v':'5','vi':'6','vii':'7','viii':'8','ix':'9'}
def norm(t):
    t=unicodedata.normalize('NFKD',t); t=''.join(c for c in t if not unicodedata.combining(c)).lower()
    t=re.sub(r'\s*[\(\[][^\)\]]*[\)\]]','',t)
    t=re.sub(r'^(.*?), (the|a|an)( - |$)',r'\2 \1\3',t)
    t=t.replace('&',' and ').replace("'",'').replace('’','')
    t=re.sub(r'[^a-z0-9]+',' ',t).strip()
    t=re.sub(r'^the ','',t)
    t=' '.join(ROMAN.get(w,w) for w in t.split())
    return t
def parse(v):
    v=v.strip().strip('"')
    m=re.match(r'^([\d.]+)\s*/\s*([\d.]+)',v)
    if m:
        a,b=float(m.group(1)),float(m.group(2))
        return 100*a/b if b>0 and a<=b else None
    m=re.match(r'^([\d.]+)\s*%',v)
    if m: return float(m.group(1))
    if v and set(v)<= {'★','☆'}: n=v.count('★'); d=6 if len(v)==6 else 5; return 100*n/max(d,len(v))
    return None
# scores per game: list of (score, qualifier platform)
sc=collections.defaultdict(list)
for r in csv.DictReader(open('scores.csv')):
    s=parse(r['val'])
    if s is not None and 0<s<=100: sc[Q(r['g'])].append((s,Q(r['qp'])))
import math
def variants(n):
    out={n}
    m=re.fullmatch(r'(.+?) and (.+)',n)
    if m:
        a,b=m.group(1).split(),m.group(2).split()
        if len(a)<=4 and len(b)<=4:
            out.add(' '.join(a)); out.add(' '.join(b))
            if len(a)>=2: out.add(' '.join(a[:-1]+b))
    return out
plats=collections.defaultdict(set); sitelinks={}
for r in csv.DictReader(open('games_sl.csv')):
    g=Q(r['g']); plats[g].add(r['p']); sitelinks[g]=int(r['sl'])
for r in csv.DictReader(open('parents.csv')):
    g=Q(r['g'])
    if g in sitelinks: sitelinks[g]=max(sitelinks[g],int(r['psl']))
labels=collections.defaultdict(set)
for fn in ('labels.csv','labels2.csv'):
    for r in csv.DictReader(open(fn)):
        for n in variants(norm(r['l'])):
            if len(n)>=3: labels[Q(r['g'])].add(n)
FAME_TOP=40
def fame(sl): return max(10.0, min(100.0, 100*math.log1p(sl)/math.log1p(FAME_TOP)))
def game_scores(g):
    out={}
    f=fame(sitelinks.get(g,0))
    for p in plats[g]:
        vals=[x for x,qp in sc[g] if not qp or qp==p]
        v=0.4*f+0.6*statistics.mean(vals) if vals else f
        for sysn in PLAT.get(p,[]): out[sysn]=max(out.get(sysn,0),v)
    return out
con=sqlite3.connect(DB); cur=con.cursor()
rows=cur.execute('select id,name,system,serial,title from games').fetchall()
BAD=re.compile(r'\((?:[^)]*\b)?(Pirate|Hack|Proto|Prototype|Beta|Demo|Sample|Kiosk|Debug|Program|Tech Demo|Trial|Preview)\b|\[(h|b|p)[0-9 \]]',re.I)
rows=[r for r in rows if not BAD.search(r[1] or '')]
idx=collections.defaultdict(list)
base={}
for i,name,sysn,serial,title in rows:
    b=norm(title if sysn in ('fbneo','mame2003plus') and title else name or '')
    base[i]=b; idx[(sysn,b)].append(i)
    b2=re.sub(r' (version|edition)$','',b)
    if b2!=b: idx[(sysn,b2)].append(i)
direct=collections.defaultdict(list)   # row id -> scores
matched_games=0
for g in plats:
    gs=game_scores(g)
    hit=False
    for sysn,s in gs.items():
        for target in [sysn]+ALSO.get(sysn,[]):
            ids=set()
            for l in labels[g]: ids.update(idx.get((target,l),[]))
            if target!=sysn and ids and any(idx.get((sysn,l)) for l in labels[g]): continue
            for i in ids: direct[i].append(s); hit=True
    matched_games+=hit
# region groups: union-find over same (system, base) and same Nintendo game code
par={}
def f(x):
    while par.get(x,x)!=x: par[x]=par.get(par[x],par[x]); x=par[x]
    return x
def u(a,b): par[f(a)]=f(b)
PREFIXES={'SHVC','SNSP','SNSN','SNSA','SNSE','DMG','CGB','AGB','NTR','TWL','CTR','KTR','NUS','MGB','VUE','MIN'}
CODE_SYS={'gb','gbc','gba','nds','3ds','n64','snes','virtualboy','pokemini'}
bycode=collections.defaultdict(list)
for i,name,sysn,serial,title in rows:
    if sysn in CODE_SYS and serial:
        parts=[p for p in serial.split('-') if re.fullmatch(r'[A-Z0-9]{4}',p) and p not in PREFIXES]
        if len(parts)==1 and not re.fullmatch(r'\d{4}',parts[0]): bycode[(sysn,parts[0][:3])].append(i)
for k,l in list(idx.items())+list(bycode.items()):
    for x in l[1:]: u(l[0],x)
groups=collections.defaultdict(list)
for i,*_ in rows: groups[f(i)].append(i)
final={}
for gid,members in groups.items():
    scored={i:max(direct[i]) for i in members if direct[i]}
    if not scored: continue
    fill=statistics.mean(scored.values())
    for i in members: final[i]=round(scored.get(i,fill))
by_sys=collections.Counter(); tot=collections.Counter()
for i,name,sysn,serial,title in cur.execute('select id,name,system,serial,title from games').fetchall():
    tot[sysn]+=1
    if i in final: by_sys[sysn]+=1
print('wikidata games',len(plats),'matched',matched_games,'rows direct',sum(1 for v in direct.values() if v),'rows final',len(final))
for s in sorted(tot): print(f'{s:14} {by_sys[s]:6}/{tot[s]}')
json.dump({str(k):v for k,v in final.items()},open('final.json','w'))
if WRITE:
    cols=[r[1] for r in cur.execute('pragma table_info(games)')]
    if 'score' not in cols: cur.execute('ALTER TABLE games ADD COLUMN score INTEGER')
    cur.execute('UPDATE games SET score=NULL')
    cur.executemany('UPDATE games SET score=? WHERE id=?',[(v,k) for k,v in final.items()])
    con.commit(); cur.execute('VACUUM'); print('written')
