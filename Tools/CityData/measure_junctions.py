"""Measures street blocks and junctions in the same 300 m circles as measure_city.py, from fetch_overture.py's segment.parquet.
Needs: pip install pyarrow shapely pyproj numpy. Prints metres."""
import pyarrow.parquet as pq,shapely,shapely.ops,numpy as np,collections
from pyproj import Transformer
T=Transformer.from_crs(4326,2326,always_xy=True)
s=pq.read_table("segment.parquet");g=shapely.transform(shapely.from_wkb(s["geometry"].to_pylist()),lambda a:np.column_stack(T.transform(a[:,0],a[:,1])))
c=np.array([x or "" for x in s["class"].to_pylist()]);keep=np.isin(c,["primary","secondary","tertiary","residential","unclassified","living_street","trunk"])
A={"Sham Shui Po":(114.1622,22.3305),"Mong Kok":(114.1700,22.3185),"To Kwa Wan":(114.1880,22.3175)}
U=shapely.union_all(g[keep]) # splits lines where they cross
for n,ll in A.items():
    C=shapely.Point(T.transform(*ll)).buffer(300)
    F=[f for f in shapely.ops.polygonize(U) if C.contains(f.centroid) and f.area>800]
    e=[]
    for f in F:
        q=np.array(shapely.minimum_rotated_rectangle(f).exterior.coords)[:3];e.append(sorted(np.hypot(*np.diff(q,axis=0).T)))
    e=np.array(e);deg=collections.Counter()
    for l in U.geoms:
        for p in(l.coords[0],l.coords[-1]):deg[(round(p[0],1),round(p[1],1))]+=1
    j=collections.Counter(min(v,4) for p,v in deg.items() if C.contains(shapely.Point(p)))
    print(n,"blocks",len(F),"short",np.percentile(e[:,0],[10,50,90]).round(),"long",np.percentile(e[:,1],[10,50,90]).round(),"3-way",j[3],"4-way",j[4])
