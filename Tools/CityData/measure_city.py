"""Measures street, plot, height and row sizes in 300 m circles, from files made by fetch_overture.py.
Run in the folder holding them. For another city change A (centres) and the 2326 grid to a local metric one.
Needs: pip install pyarrow shapely pyproj numpy matplotlib. Writes out.json (metres) and map.png."""
import pyarrow.parquet as pq,shapely,numpy as np,json,collections
from pyproj import Transformer
T=Transformer.from_crs(4326,2326,always_xy=True)  # HK 1980 grid, metres
def geo(t): return shapely.transform(shapely.from_wkb(t["geometry"].to_pylist()),lambda a:np.column_stack(T.transform(a[:,0],a[:,1])))
b=pq.read_table("building.parquet");bg=geo(b);bh=np.array([np.nan if x is None else x for x in b["height"].to_pylist()]);bf=np.array([np.nan if x is None else x for x in b["num_floors"].to_pylist()])
src=collections.Counter(s[0]["dataset"] for s in b["sources"].to_pylist())
s=pq.read_table("segment.parquet");sg=geo(s);sc=np.array([x or "" for x in s["class"].to_pylist()]);ss=np.array(s["subtype"].to_pylist())
p=pq.read_table("place.parquet");pg=geo(p);conf=np.array(p["confidence"].to_pylist())
print("sources",src)
A={"Sham Shui Po":(114.1622,22.3305),"Mong Kok":(114.1700,22.3185),"To Kwa Wan":(114.1880,22.3175)}
R=300
rng=np.random.default_rng(1)
def pct(a): 
    a=np.asarray(a,float);a=a[~np.isnan(a)]
    return {"n":len(a),**{f"p{q}":round(float(np.percentile(a,q)),1) for q in(10,25,50,75,90)}} if len(a) else {"n":0}
def rect(g):
    r=shapely.minimum_rotated_rectangle(g);c=shapely.get_coordinates(r);e=np.hypot(*(np.diff(c[:3],axis=0)).T);return min(e),max(e)
out={}
road={"primary","secondary","tertiary","residential","unclassified","living_street","trunk"};lane={"service","footway","pedestrian","path","alley"}
for n,ll in A.items():
    C=shapely.Point(T.transform(*ll)).buffer(R,quad_segs=32)
    valid=shapely.make_valid(bg);i=np.where(shapely.intersects(valid,C))[0]
    i=i[shapely.area(valid[i])>15]; G=valid[i];tree=shapely.STRtree(G)
    inside=shapely.within(shapely.centroid(G),C)
    w,l=np.array([rect(g) for g in G[inside]]).T
    U=shapely.union_all(G);cov=U.intersection(C).area/C.area
    gaps=[];
    for g in G[inside]:
        j=tree.query(g.buffer(12)); d=[g.distance(G[k]) for k in j if G[k] is not g]
        if d:gaps.append(min(d))
    gaps=np.array(gaps)
    # open distance straight out from each outer wall to the next building
    D=[]
    for g in G[inside]:
        for q in getattr(g,"geoms",[g]):
            c=np.array(shapely.geometry.polygon.orient(q.exterior if False else q).exterior.coords)[:,:2]
            for u,v in zip(c[:-1],c[1:]):
                e=v-u;ln=np.hypot(*e)
                if ln<2:continue
                nn=np.array([e[1],-e[0]])/ln
                for f in (np.arange(1,ln,3)/ln):
                    o=u+e*f+nn*.3
                    if U.contains(shapely.Point(o)):continue
                    r=shapely.LineString([o,o+nn*45]);P=shapely.Point(o)
                    x=[P.distance(r.intersection(G[m])) for m in tree.query(r,"intersects")]
                    if x:D.append(min(x)+.3)
    D=np.array(D);W={"road":D[(D>=8)],"lane":D[(D<8)&(D>=1)]}
    print("open-distance histogram",dict(zip(range(0,45,3),np.histogram(D,range(0,48,3))[0].tolist())))
    ins=i[inside]
    M=shapely.union_all(shapely.buffer(G[inside],.4,join_style='mitre'));M=[m for m in getattr(M,'geoms',[M]) if m.area>400]
    blk=np.array([rect(m) for m in M]).T
    pl=pg[shapely.within(pg,C)]
    hh=bh[ins];ff=bf[ins]
    out[n]=dict(buildings=int(inside.sum()),height_known=int((~np.isnan(hh)).sum()),floors_known=int((~np.isnan(ff)).sum()),frontage_width=pct(w),length=pct(l),footprint_m2=pct(shapely.area(G[inside])),height=pct(hh),floors=pct(ff),coverage=round(cov,2),touching=round(float((gaps<.3).mean()),2),gap_when_apart=pct(gaps[gaps>=.3]),street_8m_plus=pct(W["road"]),lane_1_to_8m=pct(W["lane"]),places=len(pl),row_length=pct(blk[1]),row_depth=pct(blk[0]))
    print(n,json.dumps(out[n],indent=0).replace("\n"," "),"\n")
json.dump(out,open("out.json","w"),indent=1)
import matplotlib;matplotlib.use("Agg");import matplotlib.pyplot as plt
f,ax=plt.subplots(1,3,figsize=(21,7))
for a,(n,ll) in zip(ax,A.items()):
    c=T.transform(*ll);C=shapely.box(c[0]-300,c[1]-300,c[0]+300,c[1]+300)
    for g in bg[shapely.intersects(bg,C)]:
        for q in getattr(g,"geoms",[g]):a.fill(*np.array(q.exterior.coords).T,fc="#444",ec="w",lw=.4)
    for g,k in zip(sg,sc):
        if g.intersects(C) and k in road|lane:a.plot(*np.array(g.coords).T,color="r" if k in road else "c",lw=.7)
    a.set_xlim(c[0]-300,c[0]+300);a.set_ylim(c[1]-300,c[1]+300);a.set_aspect(1);a.set_title(n)
plt.tight_layout();plt.savefig("map.png",dpi=70)
