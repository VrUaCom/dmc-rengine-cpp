import numpy as np,subprocess,json
from collections import defaultdict
v=[];faces=[];j=defaultdict(set)
for line in open('tmp/profile-0.obj'):
 t=line.split()
 if not t:continue
 if t[0]=='v':v.append([float(c) for c in t[1:4]])
 if t[0]=='g':key=t[1]
 if t[0]=='f':
  f=[int(c.split('/')[0])-1 for c in t[1:]]
  if key=='body':
   for i in range(1,len(f)-1):faces.extend([f[0],f[i],f[i+1]])
  if key.startswith('joint-'):j[key[6:]].update(f)
v=np.array(v);a=v[faces+sum([list(x) for x in j.values()],[])];v=(v-(a.min(0)+a.max(0))/2)*1.75/np.ptp(a[:,1])
import io
s=io.StringIO();np.savetxt(s,v)
v=np.loadtxt(io.BytesIO(subprocess.check_output(['tmp/rest','tmp/character_0.lsg'],input=s.getvalue().encode())))*1000
v[:,1]+=875;J={k:v[list(ids)].mean(0).round(2).tolist() for k,ids in j.items()}
print({k:u for k,u in J.items() if not k.startswith('r-') and not k.endswith(('-2','-3','-4'))})
json.dump(dict(J=J,v=v[:max(faces)+1].round(2).flatten().tolist(),tri=faces),open('labs/lsg/asg/male.json','w'),separators=(',',':'))
