"""Distances within the *live* EFB crop only. No graphics and no copied
instrument code. Each active region maps to exactly one cockpit command.
Units correspond to the two original cropped images at a 2048 atlas."""
def regions(levelup):
    slots={}
    def area(name,l,t,r,b):
        slots[name]=[l,t,r,b]
    # Modal number pad has priority over the underlying page.
    for row,keys in enumerate(('789','456','123',('0','comma','enter'))):
        for col,k in enumerate(keys):
            x=(386,438,492)[col] if levelup else (381,435,491)[col]
            y=(206,262,316,369)[row] if levelup else (211,264,317,367)[row]
            area('numpad_'+k,x-24,y-23,x+24,y+23)
    area('numpad_clr',458,98,490,135)
    area('numpad_close',493,98,532,135)
    area('numpad_minus',342,144,384,181)
    area('back',52,527,252,599 if levelup else 590)
    area('home',329,527,545,599 if levelup else 590)
    area('spec',594,527,862,599 if levelup else 590)
    area('info',825,0,879,42)
    area('left',0,96,61,518)
    area('right',820 if levelup else 835,96,880 if levelup else 894,518)
    # A single page can combine the narrow performance columns and whole
    # rows. Narrow fields win; a masked field cannot be chosen.
    rows=(64,131,174,219,263,309,353,397,443,487) if levelup else (66,134,176,221,264,308,353,396,442,484)
    for i in range(7):
        y=rows[i+1]
        area('perf'+str(i+1),160,y-19,426,y+19)
        area('perf'+str(i+9),450,y-19,709 if levelup else 723,y+19)
    area('perf8',308,423,533,463)
    area('perf16',709 if levelup else 725,420,817 if levelup else 834,462)
    for i in range(8):
        x=(68,258,448,638)[i%4]
        y=(89 if levelup else 93)+169*(i//4)
        area('menu'+str(i+1),x,y,x+172,y+150)
    for i,y in enumerate(rows):
        area('line'+str(i),64,y-19,816 if levelup else 830,y+19)
    assert len(slots)==55
    return slots
EFB=['power']+list(regions(False))
AVITAB='zoom_in zoom_out recentre pan_left pan_right pan_up pan_down'.split()
def tablet_controls(out,first):
    z,l=regions(False),regions(True)
    assert z.keys()==l.keys()
    # Browser receives only normalized hit boxes and fixed symbolic IDs.
    hit=[[name,z[name],l[name]]for name in z]
    gates=[]
    for name in EFB:
        typ,index='TP_'+name.upper(),0
        for prefix,offset in (('line',0),('menu',1),('perf',1)):
            if name.startswith(prefix):
                typ='TP_'+prefix.upper();index=int(name[len(prefix):])-offset
        if name.startswith('numpad_'):typ='TP_PAD'
        gates.append('    {%s,%d},\n'%(typ,index))
    gates+=['    {TP_AVI,0},\n' for _ in AVITAB]
    (out/'tabkeys.inc').write_text(''.join(gates),'ascii')
    return hit
