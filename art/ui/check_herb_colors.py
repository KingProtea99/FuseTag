"""Color-blind check of herb colors: Machado 2009 matrices (severity 1.0), CIELAB distance of the closest pair.
    python3 -I art/ui/check_herb_colors.py moonpetal=C8D8FF embermoss=FF7A3C ...   (docs/VISUAL_OVERHAUL_2026-12-10/05_ILLUSTRATION_UI.md 6.2)"""
import itertools,math,sys
M={'normal':[[1,0,0],[0,1,0],[0,0,1]],
'protan':[[0.152286,1.052583,-0.204868],[0.114503,0.786281,0.099216],[-0.003882,-0.048116,1.051998]],
'deutan':[[0.367322,0.860646,-0.227968],[0.280085,0.672501,0.047413],[-0.011820,0.042940,0.968881]],
'tritan':[[1.255528,-0.076749,-0.178779],[-0.078411,0.930809,0.147602],[0.004733,0.691367,0.303900]]}
lin=lambda c:((c/255+0.055)/1.055)**2.4 if c/255>0.04045 else c/255/12.92
def lab(r,g,b):
    X=0.4124*r+0.3576*g+0.1805*b;Y=0.2126*r+0.7152*g+0.0722*b;Z=0.0193*r+0.1192*g+0.9505*b
    f=lambda t:t**(1/3) if t>0.008856 else 7.787*t+16/116
    fx,fy,fz=f(X/0.9505),f(Y),f(Z/1.089); return (116*fy-16,500*(fx-fy),200*(fy-fz))
rows=[a.split('=') for a in sys.argv[1:]]
for name,m in M.items():
    L={}
    for n,h in rows:
        c=[lin(int(h[i:i+2],16)) for i in (0,2,4)]
        L[n]=lab(*[max(0,min(1,sum(m[j][k]*c[k] for k in range(3)))) for j in range(3)])
    d,a,b=min((math.dist(L[a],L[b]),a,b) for a,b in itertools.combinations(L,2))
    print(f"{name:7s} worst {a}-{b} {d:.0f}")
