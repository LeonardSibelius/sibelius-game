"""Generate alternate Eclipse materials that follow the audio mix clock."""
import unreal as u,sys,os
here=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,here)
import paint as p
from paint import *
p.P='/Game/Maps/Eclipse/Deck'
lib.make_directory(p.P)
s=open(os.path.join(here,'palette.py'),encoding='utf-8-sig').read()
s=s[s.index('def shader('):s.index('if not lib.does_asset_exist(')]
s=s.replace("expr('Time',","clock(")
def clock(x,y):
    return expr('ScalarParameter',x,y,parameter_name='MixTime',default_value=0.)
exec(s)
u.log("ECLIPSE: venue clock materials saved")
