"""Downloads buildings, streets and places for a box of a real city from Overture Maps into the current folder.
Usage, from an empty folder outside the repo: python fetch_overture.py XMIN YMIN XMAX YMAX [RELEASE]   (longitude/latitude)
Needs: pip install pyarrow fsspec aiohttp requests. The data is ODbL: keep it out of this repo, see Docs/DISTRICT_PROFILES.md."""
import re,requests,sys,concurrent.futures as cf,fsspec,pyarrow.parquet as pq,pyarrow as pa
B="https://overturemaps-us-west-2.s3.amazonaws.com/"; R="release/%s/"%(sys.argv[5] if len(sys.argv)>5 else "2026-12-16.0")
X0,Y0,X1,Y1=map(float,sys.argv[1:5])
S=requests.Session()
def ls(pre):
    out=[];tok=None
    while 1:
        p={"list-type":"2","prefix":pre}
        if tok:p["continuation-token"]=tok
        t=S.get(B,params=p).text; out+=re.findall(r"<Key>(.*?)</Key>",t)
        m=re.search(r"<NextContinuationToken>(.*?)<",t)
        if not m:return [k for k in out if k.endswith("parquet")]
        tok=m[1]
fs=fsspec.filesystem("https",client_kwargs={"trust_env":True},block_size=2**20)
def groups(k):
    f=pq.ParquetFile(fs.open(B+k)); md=f.metadata; ix={md.schema.column(i).path:i for i in range(md.num_columns)}
    g=[]
    for r in range(md.num_row_groups):
        rg=md.row_group(r); s=lambda c:rg.column(ix[c]).statistics
        if s("bbox.xmin").min<=X1 and s("bbox.xmax").max>=X0 and s("bbox.ymin").min<=Y1 and s("bbox.ymax").max>=Y0:g.append(r)
    return k,g
import pyarrow.compute as pc
for name,pre,cols in [("building","theme=buildings/type=building/",["id","geometry","height","num_floors","class","subtype","sources","bbox"]),("segment","theme=transportation/type=segment/",["id","geometry","class","subtype","subclass","bbox","width_rules"]),("place","theme=places/type=place/",["id","geometry","basic_category","confidence","bbox"])]:
    keys=ls(R+pre)
    with cf.ThreadPoolExecutor(12) as ex: hit=[h for h in ex.map(groups,keys) if h[1]]
    ts=[]
    for k,g in hit:
        f=pq.ParquetFile(fs.open(B+k)); c=[c for c in cols if c in f.schema_arrow.names]
        t=f.read_row_groups(g,columns=c); b=t["bbox"]
        q=lambda n:pc.struct_field(b,n)
        m=pc.and_(pc.and_(pc.greater_equal(q("xmax"),X0),pc.less_equal(q("xmin"),X1)),pc.and_(pc.greater_equal(q("ymax"),Y0),pc.less_equal(q("ymin"),Y1)))
        ts.append(t.filter(m))
    t=pa.concat_tables(ts,promote_options="default"); pq.write_table(t,name+".parquet"); print(name,len(keys),"files",len(hit),"hit",t.num_rows,"rows",flush=True)
