import tempfile, pathlib, struct, sys, unittest
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'tools'))
from build_spell_dbc import DBC, generate, u

def write(p,fields,rows):
    p.write_bytes(struct.pack('<4s4I',b'WDBC',len(rows),fields,fields*4,1)+b''.join(struct.pack('<'+'I'*fields,*r) for r in rows)+b'\0')
class DbcTest(unittest.TestCase):
    def test_generation(self):
        with tempfile.TemporaryDirectory() as t:
            p=pathlib.Path(t);s=p/'base';s.mkdir();o=p/'out'
            ids=[1752,1766,133,116,2764,871,546,355,23920]
            rows=[]
            for i in ids:
                r=[0]*234;r[0]=i;r[131]=123;r[133]=321;r[34]=131072;rows.append(r)
            write(s/'Spell.dbc',234,rows)
            write(s/'SpellDuration.dbc',4,[[i,u(x),0,u(x)] for i,x in enumerate([6000,60000,3000,15000,5000,-1],1)])
            write(s/'SpellRange.dbc',2,[[i,0] for i in [1,2,4]])
            n=generate(s,o);self.assertEqual(n,60)
            d=DBC(o/'Spell.dbc',234);self.assertEqual(d.rows[:len(rows)],rows)
            self.assertEqual(d.ids[90006][29],350);self.assertEqual(d.ids[90016][206],350)
            self.assertEqual(d.ids[90035][29],45000);self.assertEqual(d.ids[90131][29],15000);self.assertEqual(d.ids[90131][36],3)
            self.assertEqual(d.ids[90021][96],33);self.assertEqual(d.ids[90024][96],82)
            for row in d.rows[len(rows):]:self.assertTrue(d.strings[row[136]:].split(b'\0',1)[0])
            # A second generation from already patched data must fail instead of replacing spells.
            (o/'SpellRange.dbc').write_bytes((s/'SpellRange.dbc').read_bytes());(o/'SpellDuration.dbc').write_bytes((s/'SpellDuration.dbc').read_bytes())
            with self.assertRaisesRegex(ValueError,'ID collision'):generate(o,p/'out2')
            self.assertEqual(DBC(s/'Spell.dbc',234).rows,rows)
if __name__=='__main__':unittest.main()
