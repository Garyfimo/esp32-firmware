#!/usr/bin/env python3
"""Generates the pixel-art avatars (32x32, several expressions each).

  python3 tools/gen_avatar.py [--png preview.png] [--kotlin path/to/AvatarArt.kt]

Writes main/avatar_sprites.h (firmware). With --kotlin it also writes the idle frame of each
avatar for the Android picker. To add an avatar: write a base_xxx(), an eyes_xxx(), a mouth_xxx()
and register it in CHARACTERS.

Characters: . transparent(black)  W/S/G chicken body/shade/wing  R/r comb  Y beak/bee-body  O feet/bee-shade
            F/D monkey fur/dark  T face  L muzzle  K eye/bee-stripe  B eye-shine/bee-wing  P pink  M mouth
            C bubble  H/h heart/heart-shine"""
import sys
N = 32
PAL = {'.':(0,0,0),'W':(250,246,235),'S':(218,210,196),'G':(196,189,176),'R':(232,52,52),
       'r':(168,30,40),'Y':(255,190,40),'O':(240,130,30),'K':(22,22,28),'B':(170,215,255),
       'P':(255,150,165),'M':(150,30,50),'C':(120,170,235),'H':(240,50,95),'h':(255,175,195),
       'F':(150,95,52),'D':(96,60,36),'T':(236,200,160),'L':(250,228,196)}

def blank(): return [['.']*N for _ in range(N)]
def put(g,x,y,c):
    if 0<=x<N and 0<=y<N: g[y][x]=c
def rect(g,x0,y0,x1,y1,c):
    for y in range(y0,y1+1):
        for x in range(x0,x1+1): put(g,x,y,c)
def ell(g,cx,cy,rx,ry,c,cond=None):
    for y in range(N):
        for x in range(N):
            d=((x-cx)/rx)**2+((y-cy)/ry)**2
            if d<=1 and (cond is None or cond(x,y,d)): put(g,x,y,c)

HEART5 = [".X.X.","XXXXX","XXXXX",".XXX.","..X.."]
HEART3 = ["X.X","XXX",".X."]
def heart(g,x0,y0,pat):
    for dy,row in enumerate(pat):
        for dx,ch in enumerate(row):
            if ch=='X': put(g,x0+dx,y0+dy,'H')
def heart5(g,x0,y0):
    heart(g,x0,y0,HEART5); put(g,x0+1,y0+1,'h')

def bubbles(g):
    rect(g,25,6,26,7,'C'); rect(g,27,3,28,4,'C'); rect(g,29,0,30,1,'C')
def bubbles1(g): rect(g,25,6,26,7,'C')
def bubbles2(g): rect(g,25,6,26,7,'C'); rect(g,27,3,28,4,'C')
def hearts_a(g): heart(g,24,5,HEART3); heart(g,28,1,HEART3)
def hearts_b(g): heart(g,25,4,HEART3); heart(g,28,0,HEART3)

# ------------------------------------------------------------------ chicken
def base_chicken():
    g=blank()
    for x0 in (11,19):                      # feet
        rect(g,x0,28,x0+1,29,'O'); rect(g,x0-2,30,x0+3,30,'O')
    ell(g,12.5,3.5,2.2,2.2,'R'); ell(g,16,2.2,2.6,2.4,'R'); ell(g,19.5,3.5,2.2,2.2,'R')   # comb
    ell(g,16,15.5,12.5,11.5,'W')            # body + soft shading
    ell(g,16,15.5,12.5,11.5,'S',lambda x,y,d: d>0.62 and (x-16)+(y-15.5)>2)
    ell(g,5.5,19,3.2,5.2,'G'); ell(g,26.5,19,3.2,5.2,'G')                                  # wings
    for x in range(11,22):
        if g[5][x]=='R': g[5][x]='r'
    rect(g,7,14,8,14,'P'); rect(g,23,14,24,14,'P')   # blush
    rect(g,15,18,16,19,'R')                          # wattle
    return g

def eyes_chicken(g,kind):
    L,Rx=9,20
    if kind=='open':
        for x in (L+1,Rx+1): rect(g,x,10,x+1,12,'K'); put(g,x,10,'B')
    elif kind=='wide':
        for x in (L,Rx+1): rect(g,x,9,x+2,12,'K'); put(g,x,9,'B')
    elif kind=='blink':
        for x in (L,Rx): rect(g,x,12,x+3,12,'K')
    elif kind=='happy':
        for x in (L,Rx):
            put(g,x,12,'K'); put(g,x+1,11,'K'); put(g,x+2,11,'K'); put(g,x+3,12,'K')
    elif kind=='love':
        for x0 in (9,19): heart5(g,x0,9)
    elif kind=='up':
        for x in (L+2,Rx+2): rect(g,x,9,x+1,11,'K'); put(g,x+1,9,'B')
    elif kind in ('cry1','cry2'):
        for x in (L,Rx): rect(g,x,12,x+3,12,'K')                     # squeezed-shut eyes
        ph=0 if kind=='cry1' else 1                                  # tears fall 1px between frames
        for tx in (L+1,Rx+2):
            for ty in (13+ph,14+ph,16+ph,17+ph): put(g,tx,ty,'C')

def mouth_chicken(g,open_):
    open_={'smile':False,'frown':True}.get(open_,open_)   # a beak can't smile/frown: closed / wailing
    if not open_:
        rect(g,14,13,17,14,'Y'); rect(g,15,15,16,15,'O')
    else:
        rect(g,14,13,17,13,'Y'); rect(g,15,14,16,14,'Y')
        rect(g,14,15,17,16,'M'); rect(g,15,17,16,17,'O')

# ------------------------------------------------------------------ monkey
def base_monkey():
    g=blank()
    ell(g,16,28.5,9,4.2,'F')                       # body
    ell(g,16,28.5,5,3.2,'T')                       # belly
    ell(g,4.5,14.5,4.2,4.2,'F'); ell(g,27.5,14.5,4.2,4.2,'F')       # ears
    ell(g,4.8,14.5,2.2,2.4,'P'); ell(g,27.2,14.5,2.2,2.4,'P')
    ell(g,16,14,11.5,10.5,'F')                     # head
    ell(g,16,14,11.5,10.5,'D',lambda x,y,d: y<6.5 and d>0.62)       # darker hairline
    rect(g,15,3,17,4,'D'); put(g,16,2,'D'); put(g,14,4,'D'); put(g,18,4,'D')   # tuft
    ell(g,11.8,13,4.8,4.3,'T'); ell(g,20.2,13,4.8,4.3,'T'); ell(g,16,17,8.6,6.5,'T')   # face
    ell(g,16,20.5,5.2,3.4,'L')                     # muzzle
    put(g,15,19,'D'); put(g,17,19,'D')             # nostrils
    return g

def eyes_monkey(g,kind):
    if kind=='open':
        rect(g,11,12,12,14,'K'); rect(g,19,12,20,14,'K'); put(g,11,12,'B'); put(g,19,12,'B')
    elif kind=='wide':
        rect(g,10,11,12,14,'K'); rect(g,19,11,21,14,'K'); put(g,10,11,'B'); put(g,19,11,'B')
    elif kind=='blink':
        rect(g,10,13,13,13,'K'); rect(g,18,13,21,13,'K')
    elif kind=='happy':
        for x in (10,18):
            put(g,x,14,'K'); put(g,x+1,13,'K'); put(g,x+2,13,'K'); put(g,x+3,14,'K')
    elif kind=='love':
        heart5(g,10,10); heart5(g,18,10)
    elif kind=='up':
        rect(g,12,11,13,13,'K'); rect(g,20,11,21,13,'K'); put(g,13,11,'B'); put(g,21,11,'B')
    elif kind in ('cry1','cry2'):
        rect(g,10,13,13,13,'K'); rect(g,18,13,21,13,'K')
        ph=0 if kind=='cry1' else 1
        for tx in (11,20):
            for ty in (14+ph,15+ph,17+ph,18+ph): put(g,tx,ty,'C')

def mouth_monkey(g,open_):
    if open_=='smile':
        for x,y in ((13,21),(14,22),(15,23),(16,23),(17,23),(18,22),(19,21)): put(g,x,y,'D')
        return
    if open_=='frown':
        for x,y in ((14,23),(15,22),(16,22),(17,22),(18,23)): put(g,x,y,'D')
        return
    if not open_:
        for x,y in ((14,22),(15,23),(16,23),(17,23),(18,22)): put(g,x,y,'D')
    else:
        rect(g,14,22,18,23,'M'); rect(g,15,24,17,24,'M'); put(g,16,24,'P')

# ------------------------------------------------------------------ bee
def base_bee():
    g=blank()
    ell(g,5.5,14,2.8,6.2,'B')                             # left wing (behind body)
    ell(g,26.5,14,2.8,6.2,'B')                            # right wing
    ell(g,16,17,10.5,10.5,'Y')                            # round gold body
    ell(g,16,17,10.5,10.5,'O',lambda x,y,d: d>0.72)       # soft darker rim
    for y in (20,21,24,25):                               # two black stripes, follow body
        for x in range(N):
            if g[y][x] in ('Y','O'): g[y][x]='K'
    for p in [(12,6),(11,5),(10,4),(10,3),(9,2),(9,1)]: put(g,*p,'F')    # left antenna (brown: black would be invisible)
    for p in [(19,6),(20,5),(21,4),(21,3),(22,2),(22,1)]: put(g,*p,'F')  # right antenna
    rect(g,8,0,9,1,'F'); rect(g,22,0,23,1,'F')            # antenna bulbs
    rect(g,9,13,10,13,'P'); rect(g,21,13,22,13,'P')       # cheek blush
    put(g,13,28,'F'); put(g,13,29,'F')                    # left legs
    put(g,19,28,'F'); put(g,19,29,'F')                    # right legs
    put(g,16,27,'D')                                      # tiny stinger tip
    return g

def eyes_bee(g,kind):
    L,Rx=11,19
    if kind=='open':
        for x in (L,Rx): rect(g,x,10,x+1,12,'K'); put(g,x,10,'B')
    elif kind=='wide':
        for x in (L-1,Rx): rect(g,x,9,x+2,12,'K'); put(g,x,9,'B')
    elif kind=='blink':
        for x in (L-1,Rx-1): rect(g,x,12,x+3,12,'K')
    elif kind=='happy':
        for x in (L-1,Rx-1):
            put(g,x,12,'K'); put(g,x+1,11,'K'); put(g,x+2,11,'K'); put(g,x+3,12,'K')
    elif kind=='love':
        heart5(g,9,9); heart5(g,18,9)
    elif kind=='up':
        for x in (L+1,Rx+1): rect(g,x,9,x+1,11,'K'); put(g,x+1,9,'B')
    elif kind in ('cry1','cry2'):
        for x in (L-1,Rx-1): rect(g,x,12,x+3,12,'K')
        ph=0 if kind=='cry1' else 1
        for tx in (L,Rx+1):
            for ty in (13+ph,14+ph,16+ph,17+ph): put(g,tx,ty,'C')

def mouth_bee(g,open_):
    if open_=='smile':
        rect(g,13,15,18,15,'K'); put(g,12,14,'K'); put(g,19,14,'K')
        return
    if open_=='frown':
        rect(g,14,15,17,15,'K'); put(g,13,16,'K'); put(g,18,16,'K')
        return
    if not open_:
        rect(g,14,15,17,15,'K')                           # small smile
        put(g,13,14,'K'); put(g,18,14,'K')                # raised corners = smile
    else:
        rect(g,14,15,17,15,'K')                           # lip
        rect(g,14,16,17,17,'M'); put(g,15,18,'M'); put(g,16,18,'M')  # open mouth

# ------------------------------------------------------------------ frames
FRAME_NAMES = ['IDLE','BLINK','TALK','THINK','LISTEN','HAPPY','LOVE','LOVE2','THINK1','THINK2','SMILE','CRY1','CRY2']

def make_frames(base,eyes,mouth):
    def f(eye,open_=False,extra=None):
        g=base(); eyes(g,eye); mouth(g,open_)
        if extra: extra(g)
        return g
    return [f('open'), f('blink'), f('open',True), f('up',False,bubbles), f('wide'),
            f('happy',True), f('love',False,hearts_a), f('love',False,hearts_b),
            f('up',False,bubbles1), f('up',False,bubbles2),
            f('happy','smile'), f('cry1','frown'), f('cry2','frown')]

CHARACTERS = [   # (id, title, frames)
    ('chicken','Chicken',make_frames(base_chicken,eyes_chicken,mouth_chicken)),
    ('monkey','Monkey',make_frames(base_monkey,eyes_monkey,mouth_monkey)),
    ('bee','Bee',make_frames(base_bee,eyes_bee,mouth_bee)),
]

def write_header(path):
    out=['/* GENERATED by tools/gen_avatar.py - edit the script, not this file. */','#pragma once',
         '#define AVATAR_N 32',
         '/* Palette lookup is in app_avatar.c: '+' '.join(PAL)+' */',
         'enum { '+', '.join(f'FR_{n}' for n in FRAME_NAMES)+', FR_COUNT };']
    for cid,_,frames in CHARACTERS:
        for name,g in zip(FRAME_NAMES,frames):
            out.append(f'static const char *const AV_{cid.upper()}_{name}[AVATAR_N] = {{')
            out += [f'    "{"".join(r)}",' for r in g]
            out.append('};')
    out.append(f'#define AVATAR_SET_COUNT {len(CHARACTERS)}')
    out.append('static const char *const AVATAR_IDS[AVATAR_SET_COUNT] = { '+', '.join(f'"{c[0]}"' for c in CHARACTERS)+' };')
    out.append('static const char *const *const AVATAR_FRAMES[AVATAR_SET_COUNT][FR_COUNT] = {')
    for cid,_,_ in CHARACTERS:
        out.append('    { '+', '.join(f'AV_{cid.upper()}_{n}' for n in FRAME_NAMES)+' },')
    out.append('};')
    open(path,'w').write('\n'.join(out)+'\n')

def write_kotlin(path):
    pal=', '.join(f"'{k}' to 0xFF{r:02X}{g:02X}{b:02X}" for k,(r,g,b) in PAL.items() if k!='.')
    out=['// GENERATED by tools/gen_avatar.py in the firmware project - do not edit.',
         'package com.garyfimo.assistant.ui','',
         'data class AvatarArt(val id: String, val title: String, val rows: List<String>)','',
         'object AvatarPalette {',f'    val colors: Map<Char, Long> = mapOf({pal})','}','',
         'val AvatarList: List<AvatarArt> = listOf(']
    for cid,title,frames in CHARACTERS:
        rows=', '.join(f'"{"".join(r)}"' for r in frames[0])
        out.append(f'    AvatarArt("{cid}", "{title}", listOf({rows})),')
    out.append(')')
    open(path,'w').write('\n'.join(out)+'\n')

def write_png(path):
    from PIL import Image
    S=4; cols=len(FRAME_NAMES); rows=len(CHARACTERS)
    sheet=Image.new('RGB',(N*S*cols,N*S*rows))
    for r,(_,_,frames) in enumerate(CHARACTERS):
        for c,g in enumerate(frames):
            im=Image.new('RGB',(N,N))
            im.putdata([PAL[g[y][x]] for y in range(N) for x in range(N)])
            sheet.paste(im.resize((N*S,N*S),Image.NEAREST),(c*N*S,r*N*S))
    sheet.save(path)

if __name__=='__main__':
    write_header('main/avatar_sprites.h')
    if '--png' in sys.argv: write_png(sys.argv[sys.argv.index('--png')+1])
    if '--kotlin' in sys.argv: write_kotlin(sys.argv[sys.argv.index('--kotlin')+1])
