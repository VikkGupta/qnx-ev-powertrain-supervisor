"""Offline target trace oracle. Never imports/executes the C library.
Separates functional conformance, timing acceptance, and proposed dispatch freshness gate.
"""
import argparse, csv, hashlib, json, math, sys, pathlib, collections, re
from types import SimpleNamespace
from plan import PLAN, GUARD_STOP, PLANT_STOP, TIMING_FAULT, ALWAYS
ROOT=pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'sil'))
# Reuse documented algebraic residual equations (not C code or expected verdicts).
from run_campaign import physics, state_valid
P=10_000_000; TTL=100_000_000
FLOAT_RELEASE=set('request_f request_r soc temp cap_f cap_r approved_f approved_r'.split())
FLOAT_STEP=set('plant_f plant_r steer mu grade mass'.split())|{f'{k}{i}' for k in ('pre','post','sample') for i in range(8)}|{f'd{i}' for i in range(32)}
def read(path,floats=(),strings=()):
    with path.open(newline='') as f:
        reader=csv.DictReader(f)
        if not reader.fieldnames or len(reader.fieldnames)!=len(set(reader.fieldnames)):raise ValueError(f'bad header in {path.name}')
        rows=[]
        for r in reader:
            if None in r or any(v is None or v=='' for v in r.values()):raise ValueError(f'malformed row in {path.name}')
            rows.append({k:(v if k in strings else float(v) if k in floats else int(v)) for k,v in r.items()})
        return rows

def same(x,y):
    return x==y or (math.isnan(x) and math.isnan(y))
def vec(r,key,n):return [r[f'{key}{i}'] for i in range(n)]
def equal_vec(a,b):return all(same(x,y) for x,y in zip(a,b))
def close(x,y):return math.isfinite(x) and math.isfinite(y) and abs(x-y)<=1e-8+1e-9*max(abs(x),abs(y))

def check_run(prefix,sc,seed,seconds,mode):
    errors=collections.Counter(); examples=[]; peaks={}; coverage=collections.Counter(); late_nonzero=0; stale_dispatch=0; first_expired_dispatch=None
    def ck(condition,tag,where):
        if not condition:
            errors[tag]+=1
            if len(examples)<25:examples.append([tag,where])
    try:
        rrows=read(pathlib.Path(str(prefix)+'_release.csv'),FLOAT_RELEASE)
        srows=read(pathlib.Path(str(prefix)+'_steps.csv'),FLOAT_STEP)
        meta,=read(pathlib.Path(str(prefix)+'_meta.csv'),strings={'scenario'})
        rc=int(pathlib.Path(str(prefix)+'.exit').read_text().strip())
        log=pathlib.Path(str(prefix)+'.log').read_text(errors='replace')
    except (OSError,ValueError,TypeError) as e:
        return dict(scenario=sc,seed=seed,functional='FAIL',timing='UNKNOWN',dispatch='UNKNOWN',errors={'EVIDENCE':1},examples=[str(e)],coverage={})
    requested=seconds*100; strict=int(mode=='strict'); diagmode=1-strict
    ck(meta['scenario']==sc and meta['seed']==seed and meta['requested']==requested and meta['mode']==diagmode,'D-identity','meta')
    ck(f'scenario={sc} seed={seed};' in log,'D-log-identity','log')
    ck(len(rrows)==meta['releases'] and len(srows)==meta['attempts'] and bool(rrows),'D-record-count','meta')
    ck(meta['stopped']==0,'D-interrupted','meta')
    if not rrows:return dict(scenario=sc,seed=seed,functional='FAIL',timing='UNKNOWN',dispatch='UNKNOWN',errors=dict(errors),examples=examples,coverage={})
    # Indexed by actual release slot, not by ordinal row; preserve substep order.
    byslot=collections.defaultdict(list)
    for q in srows:byslot[q['slot']].append(q)
    initial_vx=.5001 if sc=='low_speed' else 65. if sc=='overspeed' else 15.
    init_soc=.105 if sc=='plant_soc_dis' else .949 if sc=='plant_soc_chg' else .8
    init_temp=59. if sc=='plant_temp_derate' else 60. if sc=='plant_hot' else 25.
    state=[initial_vx,0.,0.,0.,0.,0.,init_soc,init_temp]
    last_slot=last_wake=last_seq=last_receipt=0; latched=(0.,0.); previous=(0.,0.)
    tick=completed=skips=miss_wakes=overruns=0; expected_slot=1; last_schedule=rrows[0]['scheduled']-P
    stopped=False; natural_strict_stop=False; expected_terminal=False; triggered=False; strict_missed=0; initial_receipt=None
    for idx,r in enumerate(rrows):
        slot,n=r['slot'],r['batch']; w=f'{slot}/{n}'; at=n==10; after=n>=10
        ck(not stopped,'R-no-execution-after-terminal',w)
        ck(slot==expected_slot and n==completed and r['skipped']==skips and r['scheduled']==last_schedule+slot*P,'R-slot-time-accounting',w)
        ck(r['tick_before']==tick,'P-batch-start-tick',w)
        raw_late=max(r['wake']-r['scheduled'],0); full=int(raw_late>=P);miss_wakes+=full
        ck(r['wake']>=r['scheduled'],'R-early-wake',w)
        expected_ts=last_slot if sc=='duplicate_slot' and at and r['called'] else slot
        expected_tw=last_wake-1 if sc=='clock_regress' and at and r['called'] else r['wake']
        ck((r['t_slot'],r['t_batches'],r['t_skipped'],r['t_wake'],r['t_sched'],r['t_sim'],r['t_late'],r['t_full'])==(expected_ts,completed,skips,expected_tw,r['scheduled'],completed*P,raw_late,full),'R-snapshot',w)
        group=byslot.pop(slot,[])
        wake_inj=sc in {'late_diag','late_strict','combined_late_advice'} and at
        work_inj=sc in {'overrun_diag','overrun_strict'} and at and bool(r['called'])
        dispatch_inj=sc in {'dispatch_delay','advice_expire_dispatch'} and at and bool(r['called'])
        ck(r['delay']==(1 if wake_inj else 2 if work_inj else 3 if dispatch_inj else 0),'F-delay-stimulus',w)
        if full and not wake_inj:coverage['unplanned_late_wakes']+=1
        if wake_inj:
            ck(raw_late>=25_000_000,'F-real-delay-measured',w);coverage['real_wake_delay']+=1;triggered=True
        if strict and full:
            ck(r['strict_stop']==1 and not r['called'] and not group and r['tick_after']==tick and not r['completed'] and not r['steps'],'R-strict-pre-stop',w)
            strict_missed=raw_late//P; stopped=True
            if not wake_inj:natural_strict_stop=True
            continue
        ck(r['called']==1,'G-called',w)
        ck(r['wake']<=r['start']<=r['decision'] and r['start']>0,'R-decision-timestamp',w)
        if work_inj:
            ck(r['decision']-r['start']>=25_000_000,'F-real-work-delay',w);coverage['real_work_delay']+=1;triggered=True
        # Independent scenario input contract, including all nonfault cycles.
        rf,rr=50.,75.;soc,temp=state[6],state[7];steer,mu,grade=.01,.95,0.
        if sc in {'demand_drop','regen_drop','sign_reverse','zero_demand'}:
            rf,rr={'demand_drop':(150.,180.),'regen_drop':(-150.,-180.),'sign_reverse':(150.,180.),'zero_demand':(150.,180.)}[sc]
            if after:rf,rr={'demand_drop':(5.,38.),'regen_drop':(-5.,-38.),'sign_reverse':(-50.,-75.),'zero_demand':(0.,0.)}[sc]
        if sc in {'overbound','low_mu','advice_large'}:rf=rr=10000.
        if sc=='mixed':rf,rr=100.,-100.
        if sc in {'regen','low_speed','plant_soc_chg'}:rf=rr=-1000.
        if sc in {'overspeed','plant_soc_dis','plant_temp_derate','plant_hot','advice_cap_drop'}:rf,rr=150.,180.
        if sc=='low_mu':mu=.05
        if sc=='grade_up':grade=.15
        if sc=='grade_down':grade=-.15
        if sc=='max_steer':steer=.5
        if sc=='randomized':rf=(n*73+seed*17)%801-400;rr=(n*131+seed*29)%801-400;mu=.25+.1*((n+seed)%10)
        if sc=='soc_low' and n in (10,11,12):soc={10:.1,11:.0999999,12:.1000001}[n]
        if sc=='soc_high' and n in (10,11,12):soc={10:.95,11:.9500001,12:.9499999}[n]
        if sc=='temp_high' and n in (10,11,12):temp={10:60.,11:60.0001,12:59.9999}[n]
        if at:
            if sc=='nan_demand':rf=math.nan
            if sc=='inf_demand':rr=math.inf
            if sc=='nan_soc':soc=math.nan
            if sc=='soc_out':soc=1.1
            if sc=='nan_temp':temp=math.nan
            if sc=='invalid_mu':mu=-.1
            if sc=='invalid_steer':steer=2.
            if sc=='invalid_grade':grade=math.inf
        ck(equal_vec([r['request_f'],r['request_r'],r['soc'],r['temp']],[rf,rr,soc,temp]),'F-mandatory-stimulus',w)
        # Independently define message values; no C flags used to set oracle.
        present=0;seq=receipt=session=0;caps=(0.,0.)
        if sc.startswith('advice_') or sc=='combined_late_advice':
            present=1;seq=n+1;receipt=expected_tw;session=1;caps=(30.,40.)
            if sc=='advice_cap_drop':caps=(3.,4.) if after else (150.,180.)
            if sc=='advice_large':caps=(10000.,10000.)
            if sc=='advice_expire':
                if initial_receipt is None:initial_receipt=expected_tw
                seq=1;receipt=initial_receipt
            if sc=='advice_loss' and 10<=n<20:present=0
            if sc in {'advice_stale','advice_ttl_exact','advice_expire_dispatch'} and not after:present=0
            if at:
                if sc=='advice_stale':receipt=expected_tw-TTL-1
                if sc=='advice_expire_dispatch':receipt=expected_tw-90_000_000
                if sc=='advice_ttl_exact':receipt=expected_tw-TTL
                if sc=='advice_future':receipt=expected_tw+1
                if sc=='advice_nan':caps=(math.nan,40.)
                if sc in {'advice_negative','combined_late_advice'}:caps=(30.,-1.)
                if sc=='advice_session':session=2
                if sc=='advice_zero_seq':seq=0
                if sc=='advice_replay':seq=last_seq-1
                if sc=='advice_mutate':seq=last_seq;receipt=last_receipt;caps=(31.,40.)
                if sc=='advice_receipt_regress':receipt=last_receipt-1
        ck((r['advice_present'],r['seq'],r['receipt'],r['session'])==(present,seq,receipt,session) and equal_vec([r['cap_f'],r['cap_r']],caps),'F-advisory-stimulus',w)
        time_bad=expected_ts<=last_slot or expected_tw<last_wake or completed+skips>expected_ts-1
        signal_bad=not all(map(math.isfinite,(rf,rr,soc,temp))) or not 0<=soc<=1
        aflag=0; applied=0; limits=[150.,180.]
        if time_bad:flags=144
        elif signal_bad:flags=16
        else:
            last_slot,last_wake=expected_ts,expected_tw
            if not present:aflag=1
            elif session!=1 or seq==0 or seq<last_seq:aflag=8
            elif not all(math.isfinite(v) and v>=0 for v in caps):aflag=4
            elif seq==last_seq and (receipt!=last_receipt or caps!=latched):aflag=8
            elif seq>last_seq and receipt<last_receipt:aflag=8
            elif not 0<=expected_tw-receipt<=TTL:aflag=2
            else:
                applied=1;limits=[min(c,v) for c,v in zip(limits,caps)]
                if seq>last_seq:last_seq,last_receipt,latched=seq,receipt,caps
            flags=aflag|64*full|32*int(soc<=.1 or soc>=.95 or temp>=60.)
        def permitted(req,prior,cap):
            if flags&240 or req==0 or req*prior<0:return 0.
            return math.copysign(min(abs(req),abs(prior)+20,cap),req)
        expected=(permitted(rf,previous[0],limits[0]),permitted(rr,previous[1],limits[1]))
        prior=previous; previous=expected
        ck(r['flags']==flags and r['applied']==applied,'G-exact-flags',w)
        ck(all(close(x,y) for x,y in zip((r['approved_f'],r['approved_r']),expected)),'G-authority',w)
        coverage[f'flags_{flags:02x}']+=1
        if applied:coverage['advice_accepted']+=1
        if flags&2:coverage['advice_stale']+=1
        if at or sc in ALWAYS or sc.startswith('plant_') or sc=='max_steer':
            if sc!='nominal':triggered=True
        if sc in {'demand_drop','regen_drop','advice_cap_drop','sign_reverse','zero_demand'} and at:
            # A real restriction/sign change must exercise nonzero prior output, not merely late-zero.
            if not full and not (flags&240) and min(map(abs,prior))>20:coverage['transition_exercised']+=1
        if sc=='advice_ttl_exact' and at and applied and expected_tw-receipt==TTL:coverage['ttl_exact_accepted']+=1
        if sc=='advice_loss' and 10<=n<20 and flags&1:coverage['loss_fallback']+=1
        if sc=='advice_loss' and n>=20 and applied:coverage['loss_restored']+=1
        if sc in {'overbound','advice_large'} and expected==(150.,180.):coverage['both_caps_reached']+=1
        if sc in {'soc_low','soc_high','temp_high'} and n in (10,11,12) and not full:coverage['threshold_points']+=1
        if flags&32:coverage['battery_inhibit']+=1
        if flags&64:
            coverage['late_inhibit']+=1
            if wake_inj:coverage['injected_wake_inhibit']+=1
        if flags&144:
            ck(not group and not r['completed'] and r['tick_after']==tick and not r['steps'] and not r['terminal'],'R-hard-guard-stop',w)
            ck(sc in GUARD_STOP and at,'R-unexpected-guard-stop',w)
            stopped=True;expected_terminal=sc in GUARD_STOP and at;continue
        ck(bool(group) and len(group)<=10,'P-attempt-count',w)
        if dispatch_inj and group:
            ck(group[0]['dispatch_ns']-r['decision']>=25_000_000,'F-real-dispatch-delay',w);coverage['real_dispatch_delay']+=1
        step_success=0; terminal=0
        for j,q in enumerate(group):
            loc=f'{w}/{j}'; pre=vec(q,'pre',8);post=vec(q,'post',8);d=vec(q,'d',32)
            ck(not terminal,'P-no-step-after-error',loc)
            ck(q['sub']==j and q['tick_before']==tick and q['sample_tick']==tick,'P-step-tick',loc)
            ck(q['status']==q['output_status'],'P-status-agreement',loc)
            ck(equal_vec(vec(q,'sample',8),pre),'P-prestep-output',loc)
            expected_pre=state.copy()
            if sc=='invalid_state' and at and j==0:expected_pre[1]=math.nan
            ck(equal_vec(pre,expected_pre),'D-state-continuity',loc)
            ck(q['initialized']==1 and q['mass']==(-1. if sc=='invalid_param' and at else 2000.),'F-parameter-stimulus',loc)
            ck(close(q['plant_f'],r['approved_f']) and close(q['plant_r'],r['approved_r']),'I-actual-torque-path',loc)
            ck(equal_vec([q['steer'],q['mu'],q['grade']],[steer,-.1 if sc=='partial_fault' and at and j>=5 else mu,grade]),'F-road-stimulus',loc)
            ck(q['dispatch_ns']>=r['decision']>0 and (not j or q['dispatch_ns']>=group[j-1]['dispatch_ns']),'R-dispatch-time',loc)
            if q['dispatch_ns']>=r['scheduled']+P and max(abs(q['plant_f']),abs(q['plant_r']))>1e-8:
                late_nonzero+=1
                if first_expired_dispatch is None:first_expired_dispatch={'slot':slot,'sub':j,'lateness_ns':q['dispatch_ns']-r['scheduled'],'torque':[q['plant_f'],q['plant_r']]}
            if applied and q['dispatch_ns']-receipt>TTL and max(abs(q['plant_f']),abs(q['plant_r']))>1e-8:stale_dispatch+=1
            invalid=0
            if q['mass']<0:invalid=3
            elif not all(map(math.isfinite,[q['plant_f'],q['plant_r'],q['steer'],q['mu'],q['grade']])) or abs(q['steer'])>.5 or not .05<=q['mu']<=1.5 or abs(q['grade'])>.15:invalid=5
            elif not state_valid(pre):invalid=4
            if q['status']==0:
                ck(not invalid,'P-invalid-accepted',loc)
                ck(q['tick_after']==tick+1 and state_valid(post) and d[30]==0,'P-valid-commit',loc)
                u=SimpleNamespace(front_motor_torque_request_nm=q['plant_f'],rear_motor_torque_request_nm=q['plant_r'],steering_angle_rad=q['steer'],road_friction_coefficient=q['mu'],road_grade_rad=q['grade'])
                if not invalid:
                    for fault in physics(pre,d,u,post,peaks):ck(False,'PHY-'+fault,loc)
                    # Additional independent, state-dependent power envelope and shaft/axle conversion.
                    temp0,soc0=pre[7],pre[6];thermal=min(1.,max(0.,(60-temp0)/10));dis=min(1.,max(0.,(soc0-.05)/.10));chg=min(1.,max(0.,(.95-soc0)/.05))
                    pdis=min(250000.,max(0.,360*(d[21]-360*d[22])))*thermal*dis;pchg=min(140000.,max(0.,200*(d[21]+200*d[22])))*thermal*chg
                    ck(-pchg-1e-5<=d[20]<=pdis+1e-5,'PHY-state-dependent-battery-envelope',loc)
                    for torque_i,force_i in ((13,3),(14,4)):
                        force=d[torque_i]*9/.338*(.97 if d[torque_i]>=0 else 1/.97)
                        ck(close(force,d[force_i]),'PHY-gear-force',loc)
                    if d[25]:coverage['battery_limited_steps']+=1
                    if d[31]>1e-6:coverage['unserved_aux_steps']+=1
                    if max(d[9],d[10])>=1-1e-8:coverage['friction_limit_steps']+=1
                    if abs(d[11])>16000*2*math.pi/60 and abs(d[13])+abs(d[14])<=1e-8:coverage['overspeed_zero_steps']+=1
                tick+=1;step_success+=1
            else:
                terminal=q['status']; ck(q['tick_after']==tick and equal_vec(pre,post),'P-transactional-reject',loc)
                if terminal==7:
                    rates=[d[0],d[1],d[2],pre[0]*math.cos(pre[5])-pre[1]*math.sin(pre[5]),pre[0]*math.sin(pre[5])+pre[1]*math.cos(pre[5]),pre[2],d[28],d[29]]
                    candidate=[v+.001*dv for v,dv in zip(pre,rates)]
                    ck(not invalid and state_valid(pre) and candidate[0]<.5 and d[30]==1,'P-domain-exit-justified',loc)
                else:ck(terminal==invalid and invalid!=0,'P-rejection-reason',loc)
                ck(PLANT_STOP.get(sc)==terminal and (sc in {'regen','low_speed'} or at),'P-expected-terminal',loc)
                expected_terminal=PLANT_STOP.get(sc)==terminal and (sc in {'regen','low_speed'} or at)
                if sc=='partial_fault':ck(j==5 and step_success==5,'P-partial-batch',loc)
                stopped=True
            state=post
        ck(r['tick_after']==tick and r['steps']==step_success and r['terminal']==terminal,'P-batch-accounting',w)
        if terminal:
            ck(not r['completed'] and not r['finish'],'R-terminal-no-completion',w);continue
        ck(step_success==10 and r['completed']==1 and r['finish']>=group[-1]['dispatch_ns'] if group else False,'R-completed-batch',w)
        completed+=1
        next_due=r['scheduled']+P;late_finish=r['finish']>=next_due
        stale_slots=(r['finish']-next_due)//P+1 if late_finish else 0
        if late_finish:
            if not (wake_inj or work_inj or dispatch_inj):coverage['unplanned_late_finishes']+=1
            if r['start']<next_due:
                overruns+=1
                if work_inj:coverage['injected_work_overrun']+=1
                if dispatch_inj:coverage['injected_dispatch_overrun']+=1
        if strict and late_finish:
            ck(r['strict_stop']==2,'R-strict-post-stop',w);strict_missed=stale_slots;stopped=True
            if not work_inj:natural_strict_stop=True
        else:
            ck(r['strict_stop']==0,'R-unexpected-strict-stop',w)
            add=min(stale_slots,max(0,requested-slot));skips+=add;expected_slot=slot+1+add
            ck(r['skipped_after']==skips,'R-skip-count',w)
    ck(not byslot,'D-orphan-substeps','end')
    ck(meta['tick']==tick and meta['cycles']==completed and meta['accounted']==completed+skips and meta['missed']==(strict_missed if strict_missed else skips),'R-final-accounting','end')
    ck(meta['miss_wakes']==miss_wakes and meta['overruns']==overruns,'R-final-timing-counts','end')
    ck(meta['runtime_error']==int(expected_terminal),'R-runtime-error','end')
    def log_int(label):
        m=re.findall(r'^\s*'+re.escape(label)+r'\s*:\s*(\d+)',log,re.M)
        return int(m[0]) if len(m)==1 else -1
    for label,value in [('Completed OS cycles',completed),('Completed plant substeps',tick),('Release observations',len(rrows)),('missed release slots',meta['missed']),('release deadline misses',miss_wakes),('batch execution overruns',overruns)]:ck(log_int(label)==value,'D-log-counter',label)
    invalid_counts=[log_int(x) for x in ('invalid batch timing obs.','invalid interval obs.','snapshot construction fail')]
    ck(all(x>=0 for x in invalid_counts),'D-timing-log-missing','end')
    invalid_timing=any(x!=0 for x in invalid_counts)
    expect_rc=1 if expected_terminal else 2 if (strict_missed or skips or miss_wakes or overruns or invalid_timing) else 0
    ck(rc==expect_rc,'R-exit-code','end')
    if sc in GUARD_STOP or sc in PLANT_STOP:ck(expected_terminal,'F-required-terminal','end')
    elif not strict:ck(meta['accounted']==requested and not stopped,'R-full-window','end')
    # Scenario-specific non-vacuity, separate from a real scheduler masking the stimulus.
    covered=sc=='nominal' or triggered
    if sc in {'demand_drop','regen_drop','advice_cap_drop','sign_reverse','zero_demand'}:covered=bool(coverage['transition_exercised'])
    if sc in {'late_diag','combined_late_advice'}:covered=bool(coverage['real_wake_delay'] and coverage['injected_wake_inhibit'])
    if sc=='late_strict':covered=bool(coverage['real_wake_delay'] and strict_missed and not natural_strict_stop)
    if sc=='overrun_strict':covered=bool(coverage['real_work_delay'] and strict_missed and not natural_strict_stop and coverage['injected_work_overrun'])
    if sc=='overrun_diag':covered=bool(coverage['real_work_delay'] and coverage['injected_work_overrun'])
    if sc in {'dispatch_delay','advice_expire_dispatch'}:covered=bool(coverage['real_dispatch_delay'] and coverage['injected_dispatch_overrun'])
    if sc=='advice_expire':covered=bool(coverage['advice_accepted'] and coverage['advice_stale'])
    if sc in {'advice_valid','advice_ttl_exact','advice_cap_drop','advice_large'}:covered=covered and bool(coverage['advice_accepted'])
    if sc=='advice_ttl_exact':covered=bool(coverage['ttl_exact_accepted'])
    if sc=='advice_loss':covered=bool(coverage['advice_accepted'] and coverage['loss_fallback'] and coverage['loss_restored'])
    if sc in {'overbound','advice_large'}:covered=bool(coverage['both_caps_reached'])
    if sc in {'soc_low','soc_high','temp_high'}:covered=coverage['threshold_points']==3
    if sc=='overspeed':covered=bool(coverage['overspeed_zero_steps'])
    if sc=='low_mu':covered=bool(coverage['friction_limit_steps'])
    if sc in {'plant_soc_dis','plant_soc_chg','plant_temp_derate','plant_hot'}:covered=bool(coverage['battery_limited_steps'])
    if sc=='plant_hot':covered=covered and bool(coverage['unserved_aux_steps'])
    timing='FAIL' if (miss_wakes or skips or overruns or strict_missed or invalid_timing) else 'PASS'
    # Do not hide natural misses occurring away from the intentional delay.
    if sc in TIMING_FAULT and covered and not invalid_timing and not (coverage['unplanned_late_wakes'] or coverage['unplanned_late_finishes']):timing='INJECTED_MISS_OBSERVED'
    if expected_terminal and timing=='PASS':timing='NOT_FULL_WINDOW'
    return dict(scenario=sc,seed=seed,functional='FAIL' if errors else 'PASS' if covered else 'INCONCLUSIVE',timing=timing,dispatch='FINDING' if late_nonzero or stale_dispatch else 'NO_VIOLATION_OBSERVED',late_nonzero_steps=late_nonzero,expired_advice_dispatch_steps=stale_dispatch,first_expired_dispatch=first_expired_dispatch,errors=dict(errors),examples=examples,coverage=dict(coverage),releases=len(rrows),attempts=len(srows),successful_steps=tick,skipped=meta['missed'],max_wake_ns=max(max(0,r['wake']-r['scheduled']) for r in rrows),residuals=peaks,exit=rc)

def audit(root,manifest):
    results=[]
    runs=manifest.get('runs',[])
    if not runs or len({p.get('prefix') for p in runs})!=len(runs):
        print('FAIL: missing or duplicate campaign plan entries');return 1
    if any(p.get('scenario') not in PLAN or not isinstance(p.get('seed'),int) or not isinstance(p.get('seconds'),int) or not 1<=p['seconds']<=60 or p.get('mode') not in ('strict','diagnostic') or not re.fullmatch(r'[A-Za-z0-9_]+',str(p.get('prefix'))) for p in runs):
        print('FAIL: malformed campaign plan');return 1
    args=manifest.get('args')
    if args is not None:
        requested=set(args.get('scenario') or PLAN)
        wanted={f'{name}_r{rep+1:02d}' for name in requested for rep in range(args['reps'])}|{f'baseline_{i+1:02d}_traced' for i in range(args['baseline_trials'])}
        if wanted!={p['prefix'] for p in runs}:
            print('FAIL: run inventory differs from campaign configuration');return 1
        for p in runs:
            if p['prefix'].startswith('baseline_'):
                if p['scenario']!='nominal' or p['seconds']!=args['nominal_sec'] or p['mode']!='diagnostic':print('FAIL: baseline plan mismatch');return 1
            else:
                name,rep=p['prefix'].rsplit('_r',1)
                if (p['scenario'],p['seed'],p['seconds'],p['mode'])!=(name,args['seed']+int(rep)-1,PLAN[name]['seconds'],PLAN[name]['mode']):print('FAIL: scenario plan mismatch');return 1
    for p in runs:
        try:res=check_run(root/p['prefix'],p['scenario'],p['seed'],p['seconds'],p['mode'])
        except (KeyError,ValueError,TypeError,OverflowError,IndexError) as e:res=dict(scenario=p['scenario'],seed=p['seed'],functional='FAIL',timing='UNKNOWN',dispatch='UNKNOWN',errors={'D-MALFORMED':1},examples=[str(e)],coverage={})
        results.append(res)
        print(f"{p['prefix']:35} {res['functional']:12} timing={res['timing']:23} dispatch={res['dispatch']:22} steps={res.get('successful_steps',0):5} skipped={res.get('skipped',0)}",flush=True)
        if res['errors']:print('  ',res['examples'][:5],flush=True)
    totals=collections.Counter(r['functional'] for r in results)
    summary={'functional':dict(totals),'timing':dict(collections.Counter(r['timing'] for r in results)),'dispatch_findings':sum(r['dispatch']=='FINDING' for r in results),'successful_steps':sum(r.get('successful_steps',0) for r in results),'releases':sum(r.get('releases',0) for r in results),'attempts':sum(r.get('attempts',0) for r in results),'runs':results}
    (root/'verification.json').write_text(json.dumps(summary,indent=2));print(json.dumps({k:v for k,v in summary.items() if k!='runs'},indent=2))
    return 1 if totals['FAIL'] else 3 if totals['INCONCLUSIVE'] else 2 if summary['dispatch_findings'] or summary['timing'].get('FAIL') else 0

def main():
    p=argparse.ArgumentParser();p.add_argument('directory',type=pathlib.Path);a=p.parse_args();manifest=json.loads((a.directory/'campaign.json').read_text());return audit(a.directory,manifest)
if __name__=='__main__':sys.exit(main())
