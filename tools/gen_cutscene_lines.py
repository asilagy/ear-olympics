#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""Collect every line of the six cutscenes, with its shot and its time, from the locked scenes' own scripts: STORY_DIR/lines.json,
which gen_cutscenes.py reads.

    gen_cutscene_lines.py STORY_DIR        (it holds s2 to s7, each with the locked scene's source folder)"""
import json
import os
import re
import subprocess
import sys

W = os.path.abspath(sys.argv[1])
os.environ['EO_REPO'] = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
o=[]
# scene 2
src=open(W+'/s2/source/scene2_video_v26.py').read()
m=json.load(open(W+'/s2/source/marks26.json'))
sys.path.insert(0,W+'/s2/source'); os.chdir(W+'/s2/source')
import scene2_video_v26 as S2
say=[]
def brk(s,first,second=None):   # sentence breaths
    r=''
    for i,ch in enumerate(s):
        r+=ch
        if ch in '.?!' and i+1<len(s) and s[i+1]==' ': r+='|'
    return r
for n,p,a,b,L in S2.S:
    if not a: continue
    if n in S2.FLOW:
        rh=S2.rhythm(a,b); say.append(dict(shot=n,card=0,at=0,cps=30,text=brk(a,1)));
        if b: say.append(dict(shot=n,card=0,at=rh[len(a)]-1/30,cps=30,text=brk(b,0)))
    elif n=='doze': say+= [dict(shot=n,card=0,at=0,cps=30,text=a),dict(shot=n,card=0,at=len(a)/30+1.0,cps=9,text=b+'...')]
    elif n=='you': say+= [dict(shot=n,card=0,at=1.2,cps=30,text=a),dict(shot=n,card=0,at=1.2+2.2+len(a)/30 if 0 else 1.2+max(2.2,len(a)/30)+0,cps=30,text=b)]
    else:
        say.append(dict(shot=n,card=0,at=0,cps=30,text=a))
        if b: say.append(dict(shot=n,card=0,at=len(a)/30+.7,cps=30,text=b))
for at,who,words,cps in S2.dream23.SAY: say.append(dict(shot='dream',card=at,at=at-len(who)/cps,cps=cps,text=who+words))
o.append(dict(scene=2,shots=[('title',6.4)]+[(n,m['M'][n][1]) for n,*_ in S2.S],say=say))
# typed(): with b, after a: int((t-gap)*30) >= len(a) -> second starts gap later: matches above
m=json.load(open(W+'/s3/source/marks3.json')); say=[]
for k in sorted(m['L'],key=lambda k:(m['M'][m['WHERE'][k]][0],m['AT'][k])): say.append(dict(shot=m['WHERE'][k],card=0,at=m['AT'][k],cps=m['CPS'][k],text=m['L'][k]))
for a,l,s,z in m['RANT']: say.append(dict(shot='rant',card=a,at=a,cps=1,text=s))
o.append(dict(scene=3,shots=[('title',6.4)]+[(n,v[1]) for n,v in m['M'].items()],say=say))
for k in (4,5,6):
    m=json.load(open(W+f'/s{k}/source/marks{k}.json')); say=[]; sh=[(n,v[1]) for n,v in m['M'].items()]
    for n,l in sh:
        for at,rows in m['L'].get(n,[]):
            if not rows: say.append(dict(shot=n,card=at,at=at,cps=1,text=''))
            for s,a,c in rows: say.append(dict(shot=n,card=max(0,at),at=max(0,a),cps=c,text=s))
        if n in m.get('RANT',{}): say.append(dict(shot=n,card=0,at=0,cps=1,text=m['RANT'][n]))
    o.append(dict(scene=k,shots=sh,say=say))
# scene 7: its shots in the order they play ('loud' was put in later); a '|' of its script is five letters long, which is '_' here
m=json.load(open(W+'/s7/source/marks7_v8.json')); say=[]
sh=sorted(((n,l,a+(m['GL'] if n!='loud' and a>=m['GAP']-1e-6 else 0)) for n,(a,l) in m['M'].items()),key=lambda q:q[2])
for n,l,_ in sh:
    for at,rows in m['L'].get(n,[]):
        for s,a,c in rows: say.append(dict(shot=n,card=at,at=a,cps=c,text=s.replace('|','_')))
o.append(dict(scene=7,shots=[(n,l) for n,l,_ in sh],say=say))
json.dump(o,open(W+'/lines.json','w'),ensure_ascii=False,indent=1)
print([len(x['say']) for x in o],[len(x['shots']) for x in o])
