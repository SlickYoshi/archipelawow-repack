import sys,struct,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from build_mario_gear import rows,profile,sql,BASE,ILVL
from build_gear_item_dbc import build,HEADER,REC
class Gear(unittest.TestCase):
 def test_all_entries(self):
  r=list(rows()); self.assertEqual([x['entry'] for x in r],list(range(BASE,BASE+4032))); self.assertTrue(all(len(x['stats'])<=10 and x['display']>0 for x in r));self.assertEqual(sql(r),(Path(__file__).resolve().parents[1]/'data/sql/db-world/2026_12_12_01_mario_gear.sql').read_text())
 def test_profiles(self):
  for rank in range(5):
   for role in range(3):
    p=profile(80,role,rank); self.assertTrue(all(x['ilvl']==ILVL[rank] for x in p));self.assertEqual(len(p),16)
    total=lambda k:sum(x['stats'].get(k,0) for x in p)
    if role==0:self.assertEqual(total(31),263);self.assertEqual(total(37),214);self.assertGreater(total(4),0)
    elif role==1:self.assertEqual(total(12),689);self.assertEqual(p[-1]['inv'],14);self.assertGreater(p[-1]['block'],0)
    else:self.assertEqual(total(31),446);self.assertGreater(total(45),0);self.assertEqual(p[-1]['inv'],23)
    self.assertEqual(p[-2]['inv'],21); self.assertEqual(p[-2]['sub'],13)
  for role in range(3):
   for level in range(1,80):
    low=profile(level,role,0);high=profile(level+1,role,0)
    for l,h in zip(low,high):self.assertGreaterEqual(sum(h['stats'].values()),sum(l['stats'].values()))
 def test_dbc(self):
  displays=sorted({r['display'] for r in rows()});old=b''.join(REC.pack(i+1,4,0,-1,0,d,1,0) for i,d in enumerate(displays));data=HEADER.pack(b'WDBC',len(displays),8,32,1)+old+b'\0';out=build(data);self.assertEqual(HEADER.unpack_from(out)[1],len(displays)+4032);self.assertEqual(out[20:20+len(old)],old);self.assertEqual(out[-1:],b'\0');self.assertEqual(REC.unpack_from(out,20+len(old))[0],BASE)
  with self.assertRaises(ValueError):build(out)
  with self.assertRaises(ValueError):build(data[:-1])
  with self.assertRaises(ValueError):build(HEADER.pack(b'WDBC',0,8,32,1)+b'\0')
if __name__=='__main__':unittest.main()
