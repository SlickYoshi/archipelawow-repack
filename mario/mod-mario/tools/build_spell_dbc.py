#!/usr/bin/env python3
"""Append only Mario spells to legally supplied WotLK 3.3.5a (12340) DBCs."""
import argparse, pathlib, struct, sys

class DBC:
    def __init__(self, path, fields=None):
        data=path.read_bytes()
        if len(data)<20: raise ValueError(f'{path}: truncated header')
        magic,n,f,size,slen=struct.unpack_from('<4s4I',data)
        if magic!=b'WDBC' or size!=f*4 or (fields and f!=fields) or len(data)!=20+n*size+slen:
            raise ValueError(f'{path}: unexpected WDBC layout; use build 12340')
        self.f=f; self.rows=[list(x) for x in struct.iter_unpack('<'+'I'*f,data[20:20+n*size])]
        self.strings=bytearray(data[20+n*size:]); self.ids={r[0]:r for r in self.rows}
        if len(self.ids)!=n or not self.strings or self.strings[0]!=0: raise ValueError(f'{path}: invalid IDs/string table')
    def string(self,s):
        i=len(self.strings); self.strings+=s.encode('utf-8')+b'\0'; return i
    def add(self,r):
        if r[0] in self.ids: raise ValueError(f'ID collision: {r[0]}; start from unmodified DBC or resolve conflicts')
        self.rows.append(r); self.ids[r[0]]=r
    def write(self,p):
        p.parent.mkdir(parents=True,exist_ok=True)
        with p.open('wb') as f:
            f.write(struct.pack('<4s4I',b'WDBC',len(self.rows),self.f,self.f*4,len(self.strings)))
            for r in self.rows:f.write(struct.pack('<'+'I'*self.f,*r))
            f.write(self.strings)

def u(n): return n & 0xffffffff

def generate(source, out):
    if source.resolve()==out.resolve(): raise ValueError('Output must be different from source')
    d=DBC(source/'Spell.dbc',234); durations=DBC(source/'SpellDuration.dbc',4); ranges=DBC(source/'SpellRange.dbc')
    def duration(ms):
        for r in durations.rows:
            if r[1]==u(ms) and r[3]==u(ms) and r[2]==0:return r[0]
        raise ValueError(f'Missing standard SpellDuration entry for {ms} ms')
    def spell(id,name,desc,visual,school=1,range_id=1,cd=0,gcd=1500,ms=0,damage_class=0,prevention=0):
        if visual not in d.ids or range_id not in ranges.ids:raise ValueError(f'Missing visual source {visual} or range {range_id}')
        r=[0]*234; r[0]=id; r[28]=1; r[29]=cd; r[38]=r[39]=1; r[37]=80; r[40]=duration(ms) if ms else 0; r[46]=range_id; r[68]=u(-1)
        r[131:135]=d.ids[visual][131:135]; r[136]=d.string(name); r[170]=d.string(desc); r[187]=d.string(desc)
        # Use identical English strings for every client locale, never reference another DBC's string table.
        for start in (136,170,187):r[start:start+16]=[r[start]]*16
        r[205]=133 if gcd else 0; r[206]=gcd; r[213]=damage_class; r[214]=prevention; r[225]=school
        return r
    def effect(r,i,kind,target,base=0,aura=0,misc=0):
        r[71+i]=kind; r[86+i]=target; r[80+i]=u(base-1); r[74+i]=1; r[95+i]=aura; r[110+i]=u(misc)
    def attack(id,name,visual,school,cd,gcd,range_id,klass,slow=False):
        r=spell(id,name,'Damage scales with level, equipment and Mario talents.',visual,school,range_id,cd,gcd,6000 if slow else 0,klass,1 if klass==1 else 0)
        effect(r,0,2,6,1)
        if slow:effect(r,1,6,6,-40,33)
        d.add(r)
    for i,cd in enumerate((1500,1300,1150,1000,850,700,350)):
        attack(90000+i,'Mario Punch',1752,1,cd,cd,2,2)
        attack(90010+i,'Mario Kick',1766,1,cd,cd,2,2)
    attack(90020,'Fire Flower',133,4,1500,1500,4,1)
    attack(90021,'Ice Flower',116,16,2000,1500,4,1,True)
    attack(90022,'Hammer Toss',2764,1,1500,1500,4,2)
    # Hammer suit uses a harmless dummy aura to mark the stance. Frog and Metal are exclusive with it in C++.
    r=spell(90023,'Hammer Bros. Suit','Wear the Hammer Bros. Suit for 60 seconds; enables Hammer Toss.',871,cd=60000,ms=60000);effect(r,0,6,1,1,4);d.add(r)
    r=spell(90024,'Frog Suit','Swim faster and breathe underwater for 60 seconds.',546,cd=60000,ms=60000);effect(r,0,6,1,50,58);effect(r,1,6,1,1,82);d.add(r)
    r=spell(90025,'Mario Taunt','Force an eligible enemy to attack you.',355,range_id=4,cd=8000,ms=3000);effect(r,0,114,6,1);effect(r,1,6,6,1,11);d.add(r)
    for i in range(6):
        r=spell(90030+i,'Metal Cap','15 seconds of armor and damage reduction. Talents improve protection.',871,cd=60000-i*3000,ms=15000)
        effect(r,0,6,1,50,101,1);effect(r,1,6,1,-20,87,127);effect(r,2,6,1,-1,87,126);d.add(r)
    for cap in (0,1):
        for reduction in range(16):
            id=90100+cap*16+reduction
            r=spell(id,'Mario Spell Reflect',f'Reflect up to {3 if cap else 1} eligible hostile spells for 5 seconds.',23920,cd=(30-reduction)*1000,ms=5000)
            r[34]=d.ids[23920][34];r[35]=100;r[36]=3 if cap else 1
            effect(r,0,6,1,100,28);d.add(r)
    r=spell(90080,'Mario Defensive Training','Passive armor, stamina and dodge from Metal Cap talents.',871,gcd=0,ms=-1);r[4]=64;effect(r,0,6,1,1,101,1);effect(r,1,6,1,1,80,2);effect(r,2,6,1,1,49);d.add(r)
    r=spell(90081,'Mario Guardian Presence','Passive threat from Metal Cap talents.',871,gcd=0,ms=-1);r[4]=64;effect(r,0,6,1,1,10,127);d.add(r)
    d.write(out/'Spell.dbc')
    return len([r for r in d.rows if 90000<=r[0]<=90131])

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--source',required=True,type=pathlib.Path);p.add_argument('--out',required=True,type=pathlib.Path);a=p.parse_args()
    try: print(f'Created {a.out / "Spell.dbc"}; {generate(a.source,a.out)} reserved-range spell records.')
    except (OSError,ValueError) as e:sys.exit(str(e))
if __name__=='__main__':main()
