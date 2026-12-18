"""Generate the panel map, matching Melodee pages and embedded OFL glyphs."""
import json
from pathlib import Path
from PIL import Image, ImageFont, ImageDraw

root = Path(__file__).resolve().parents[1]
out = root / 'build'
out.mkdir(exist_ok=True)
pages, sections = [], []

def section(scope, title, *rows):
    groups = [[]]
    entries = []
    for name, *cells in rows:
        assert len(cells) <= 3
        row = []
        # EDIT de-duplicates per page and packs left to right. End a page
        # before a repeated envelope control or after a short row.
        controls = groups[-1]
        ids = {str(c[0]) for c in cells if c is not None}
        if len(controls) % 3 or any(c['id'] in ids for c in controls):
            controls = []
            groups.append(controls)
        for cell in cells + [None]*(3-len(cells)):
            if cell is None:
                row.append('{-1,""}')
                continue
            idx, label = cell
            assert 0 < idx < 504 and len(label) <= 8
            row.append('{%d,"%s"}' % cell)
            controls.append(dict(id=str(idx), label=label))
        entries.append('{"%s",{%s}}' % (name, ','.join(row)))
    sections.append('{"%s",%d,{%s}}' % (title, len(rows), ','.join(entries)))
    for i, controls in enumerate(groups):
        if controls:
            suffix = f' {i + 1}' if len(groups) > 1 else ''
            pages.append(dict(name=(scope+' '+title).strip()+suffix, params=controls))

section('', 'FILTER', ('', (3,'CUTOFF'), (4,'RESO'), (5,'ENV DEP')))
section('', 'SHAPE', ('', (7,'ATTACK'), (8,'DECAY'), (9,'SUSTAIN')))
section('', 'SPACE', ('', (10,'RELEASE'), (11,'REVERB'), (12,'CHORUS')))
section('', 'TONES', *[('T%d'%(i+1), (476+i*8,'LEVEL'), (477+i*8,'PAN'), (247+43*i,'COARSE')) for i in range(4)],
        ('PATCH', (1,'LEVEL'), (2,'PAN'), (225,'ANALOG')))
for i in range(4):
    t, b, x = 'T%d'%(i+1), 243+43*i, 472+8*i
    section(t, 'WAVE', ('WAVE', (b,'GROUP'), (b+2,'FXM'), (b+3,'FXM DEP')))
    def env(time, level, depth, amp=False):
        return [('ENV %d'%(k+1), (x+7 if amp and k==3 else time+k, 'TIME '+str(k+1)),
                 (depth,'LEVEL') if amp and k==3 else (level+k, 'LEVEL '+str(k+1)),
                 None if amp and k==3 else (depth, 'LEVEL' if amp else 'ENV DEP')) for k in range(4)]
    section(t, 'PITCH', ('MAIN', (b+4,'COARSE'), (b+5,'FINE'), (x+6,'ENV DEP')), *env(b+10,b+6,x+6))
    section(t, 'FILTER', ('MAIN', (x,'CUTOFF'), (x+1,'RESO'), (x+2,'MODE')), *env(b+18,b+14,x+3))
    section(t, 'AMP', ('MAIN', (x+4,'LEVEL'), (x+5,'PAN')), *env(b+25,b+22,x+4,True))
    for j in range(2):
        o = b+28+8*j
        section(t, 'LFO '+str(j+1), ('MAIN', (o,'FORM'), (o+2-j,'RATE'), None if j else (o+1,'KEY SYNC')),
                ('TO', (o+5-j,'PITCH'), (o+6-j,'FILTER'), (o+7-j,'AMP')),
                ('START', (o+3-j,'DELAY'), (o+4-j,'FADE')))
section('PATCH','VOICE', ('KEY',(228,'ASSIGN'),(227,'LEGATO'),(226,'VELOCITY')), ('BEND',(229,'UP'),(230,'DOWN')))
section('PATCH','PORTA', ('MAIN',(232,'PORTA'),(231,'TIME')), ('MODE',(233,'MODE'),(234,'TYPE')))
section('PATCH','REVERB', ('MAIN',(235,'TYPE'),(11,'LEVEL'),(236,'TIME')), ('MORE',(237,'FEEDBACK')))
section('PATCH','CHORUS', ('MAIN',(238,'TYPE'),(12,'LEVEL'),(239,'DEPTH')), ('MORE',(240,'RATE'),(241,'FEEDBACK'),(242,'OUTPUT')))
section('PATCH','OUTPUT', ('MAIN',(1,'LEVEL'),(2,'PAN'),(225,'ANALOG')))
section('PATCH','INFO', ('INFO',))
(out/'sample-pages.json').write_text(json.dumps({'sample-pages':1,'plugin':{'vst2':'JV88'},'pages':pages},indent=1)+'\n')
(out/'sections.h').write_text('constexpr Section pages[] = {\n'+',\n'.join(sections)+'\n};\n')

# Keep the characters on a common baseline, including descenders. No font library on the MPC.
with (out/'type.h').open('w') as f:
    for name,size,weight in [('small',15,610), ('title',18,750), ('big',28,740)]:
        font=ImageFont.truetype(str(root/'tools/fonts/RobotoCondensed.ttf'),size)
        font.set_variation_by_axes([weight])
        cap=-font.getbbox('H',anchor='ls')[1]
        atlas=Image.new('L',(size*95,size+4))
        draw=ImageDraw.Draw(atlas)
        advances=[]
        for i in range(95):
            c=chr(32+i)
            draw.text((i*size,cap+3),c,font=font,fill=255,anchor='ls')
            advances.append(round(font.getlength(c)))
        print('constexpr unsigned char '+name+'Pixels[] = {',file=f)
        for y in range(atlas.height):
            print(','.join(map(str,atlas.crop((0,y,atlas.width,y+1)).tobytes()))+',',file=f)
        print('};\nconstexpr Font %s = {%d,%d,%sPixels,{%s}};'%(name,size,cap,name,','.join(map(str,advances))),file=f)
