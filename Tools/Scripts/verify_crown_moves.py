"""Compare the UE Kit audit log to a real player pass. Usage: python verify_crown_moves.py coverage/lab.log fullbout/lab.log finale/lab.log"""
from pathlib import Path
import re, sys
audit, *runs=[Path(n).read_text(encoding='utf-8-sig',errors='replace') for n in sys.argv[1:]]
play='\n'.join(runs)
inventory=re.search(r'KitCheck: loaded (\d+) of (\d+) clips',audit)
assert inventory and inventory.group(1)==inventory.group(2)=='150'
names={int(i):name for i,name in re.findall(r'KitCheck: (\d+) (.*?) beats [1-9]\d*',audit)}
assert len(names)==44
seen={int(i) for i in re.findall(r'Kit: match (\d+)',audit)}
bouts={}
for segment in play.split('Arena: player vs ')[1:]:
    segment=segment.split('bout: he steps out')[0]
    move=re.search(r'Kit: bout (\d+) ',segment)
    if not move:continue
    n=int(move.group(1))
    role=re.search(r'bout: (player|agent) wins with ',segment)
    scored=re.search(r'Arena: score (\d+) to (\d+)',segment)
    clips=re.findall(r'bout step: ([^ |]+) \| ([^ |]+)',segment)
    bouts[n]=(role.group(1) if role else '?',len(clips),'-'.join(scored.groups()) if scored else 'no count')
print('150 clips loaded. Exhibitions',len(seen),'Player sequences',len(bouts))
print('No.,Move,Exhibition,Lock-up winner,Steps played,First score')
for n,name in sorted(names.items()):
    print(n,name,n in seen,*bouts.get(n,('missing',0,'-')),sep=',')
problems=re.findall(r'no clip |Fatal error|Ensure condition failed',audit+play)
if problems or set(names)!=seen or set(names)!=set(bouts) or any(b[1]==0 or (b[0],b[2]) not in [('player','1-0'),('agent','0-1')] for b in bouts.values()):sys.exit(1)


