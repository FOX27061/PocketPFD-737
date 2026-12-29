"""Closed command list, identifiers and lamp indices shared by the two ends.
The installed 737s use these manipulator paths, including the sim/ speed and
vertical speed detents. A request never supplies an XPLM command or dataref."""
from screens import DISPLAYS
import json
FMC=(list('0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ')+
     [str(n)+side for n in range(1,7) for side in 'LR']+
     'SP clb clr crz del dep_app des exec fix hold init_ref legs menu minus n1_lim next_page period prev_page prog rte slash'.split())
MCP=('flight_director_toggle autothrottle_arm_toggle flight_director_fo_toggle '
     'change_over_press spd_interv alt_interv n1_press speed_press lvl_chg_press '
     'vnav_press lnav_press hdg_sel_press vorloc_press app_press alt_hld_press vs_press '
     'cmd_a_press cmd_b_press cws_a_press cws_b_press disconnect_toggle').split()
DIALS=['course_pilot','airspeed','heading','altitude','vertical_speed','course_copilot','bank_angle']
AP='laminar/B738/autopilot/'
SIM='sim/autopilot/'
FD='laminar/B738/button/fmc'
LAMP={
 'flight_director_toggle':'flight_director_pos','autothrottle_arm_toggle':'autothrottle_arm_pos',
 'flight_director_fo_toggle':'flight_director_fo_pos','disconnect_toggle':'disconnect_pos',
 'n1_press':'n1_status1','speed_press':'speed_status1','lvl_chg_press':'lvl_chg_status',
 'vnav_press':'vnav_status2','lnav_press':'lnav_status2','hdg_sel_press':'hdg_sel_status',
 'vorloc_press':'vorloc_status','app_press':'app_status','alt_hld_press':'alt_hld_status',
 'vs_press':'vs_status','cmd_a_press':'cmd_a_status','cmd_b_press':'cmd_b_status',
 'cws_a_press':'cws_a_status','cws_b_press':'cws_b_status','atLight':'autothrottle_status1',
 'masterL':'master_capt_status','masterR':'master_fo_status','bank':'bank_angle_pos'
}
LAMPS={k:AP+v for k,v in LAMP.items()}
LAMPS.update(execL='laminar/B738/indicators/fmc_exec_lights',execR='laminar/B738/indicators/fmc_exec_lights_fo')
def bindings():
    entries=[]
    for n,screen in [(1,'cdu'),(2,'cdufo')]:
        for f in FMC:entries.append((f'f{n}_'+f,FD+f'{n}_'+f,screen))
    for b in MCP:entries.append(('m_'+b,AP+b,'mcp'))
    for k in DIALS:
        is_sim=k in ('airspeed','vertical_speed')
        for direction in ['dn','up']:
            d='down' if is_sim and direction=='dn' else direction
            entries.append(('m_'+k+'_'+direction,(SIM if is_sim else AP)+k+'_'+d,'mcp'))
    return entries
from tablet import EFB,AVITAB,tablet_controls
def all_bindings():
    return (bindings()+[('e_'+key,'laminar/B738/tab/'+key,'efb') for key in EFB]+
            [('e_avi_'+key,'AviTab/'+key,'efb') for key in AVITAB])
def generate_controls(out):
    entries=all_bindings()
    touch=tablet_controls(out,len(bindings()))
    screens=[s[0] for s in DISPLAYS]
    ids=[k for k,_,_ in entries]
    assert len(set(FMC))==69 and len(MCP)==21 and len(set(ids))==len(entries)==236
    assert len(LAMPS)<32 and max(map(len,ids))<48
    (out/'actions.inc').write_text(''.join('    {"%s","%s",BIT(%d)},\n'%(k,p,screens.index(s)) for k,p,s in entries),'ascii')
    (out/'lamps.inc').write_text(''.join('    {"%s",%s},\n'%(v,'0.5f' if k.endswith('toggle') else '0.05f' if k.startswith('exec') else '0.015f') for k,v in LAMPS.items()),'ascii')
    (out/'controls.h').write_text('#define ACTIONS %d\n#define LAMPS %d\n#define BANK_INDEX %d\n#define EFB_FIRST %d\n#define EFB_BIT BIT(%d)\n'%(len(entries),len(LAMPS),list(LAMPS).index('bank'),len(bindings()),screens.index('efb')),'ascii')
    return json.dumps({'ids':ids,'touch':touch,'avi':AVITAB,'lamps':{k:1<<i for i,k in enumerate(LAMPS)}},separators=(',',':'))
