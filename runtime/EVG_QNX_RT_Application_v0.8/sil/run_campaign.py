"""Host SIL v2. Explicit scenario expectations, independent torque oracle and
algebraic residuals; stop each trajectory on plant failure, never auto-reset."""
import argparse,csv,ctypes as C,hashlib,json,math,os,pathlib,random,subprocess,sys,collections
from abi import Time,Advice,Result,Guardian,Input,Plant,Output,bind
ROOT=pathlib.Path(__file__).resolve().parents[1]
STATES='vx vy yaw_rate pos_x pos_y heading soc temp_c'.split()
DIAG='ax ay yaw_accel fx_f fx_r fy_f_body fy_r fz_f fz_r rho_f rho_r omega_f omega_r torque_f torque_r pmech_f pmech_r pdc_f pdc_r pbat_pre pbat ocv resistance current vterm battery_limit motor_limit_f motor_limit_r soc_rate temp_rate invalid_domain unserved_aux'.split()
SCENARIOS='nominal torque_overbound regen sign_reversal soc_low soc_high temp_high nan_front inf_rear nan_soc soc_out nan_temp advice_valid advice_stale advice_future advice_nan advice_negative advice_replay advice_mutation advice_session late_wake skipped_slot duplicate_slot invalid_mu invalid_steer invalid_grade invalid_plant_state mixed_drive_regen advice_expiry randomized demand_drop_positive demand_drop_negative cap_drop ttl_exact late_exact combined_fault clock_regression invalid_parameter low_mu uphill downhill low_speed_exit'.split()
PERIOD=10_000_000

def close(a,b,at=1e-8):return math.isfinite(a) and math.isfinite(b) and abs(a-b)<=at+1e-9*max(abs(a),abs(b))
def state_valid(x):return all(map(math.isfinite,x)) and .5<=x[0]<=80 and abs(x[1])<=40 and abs(x[2])<=5 and .05<=x[6]<=.95 and -40<=x[7]<=120

def torque(req,prior,cap):
    if req*prior<0 or req==0:return 0.
    return math.copysign(min(abs(req),cap,abs(prior)+20),req)

def physics(x,d,u,post,peaks):
    errors=[]
    def eq(n,a,b,at=1e-7):
        if math.isfinite(a) and math.isfinite(b):peaks[n]=max(peaks.get(n,0),abs(a-b))
        if not close(a,b,at):errors.append(n)
    vx,vy,r,_,_,psi,soc,temp=x
    eq('voltage',d[24],d[21]-d[23]*d[22]);eq('terminal_power',d[20],d[24]*d[23],1e-5)
    eq('dc_balance',d[20]+d[31],d[17]+d[18]+1500,1e-5);eq('chemical_power',d[21]*d[23],d[20]+d[23]**2*d[22],1e-5)
    eq('ocv',d[21],620+186*soc);eq('resistance',d[22],.035*(1+.006*(temp-25)))
    eq('soc_rate',d[28],-d[23]/432000);eq('thermal_balance',450000*d[29],d[23]**2*d[22]-100*(temp-25),1e-5)
    if not (-200-1e-7<=d[23]<=360+1e-7 and -140000-1e-5<=d[20]<=250000+1e-5 and d[24]>0 and d[22]>0):errors.append('battery_envelope')
    for ax,ti,wi,mi,di,cap,regen,pmax,req in [('f',13,11,15,17,200,160,90000,u.front_motor_torque_request_nm),('r',14,12,16,18,280,220,135000,u.rear_motor_torque_request_nm)]:
        t,w=d[ti],d[wi];eq('speed_'+ax,w,vx*9/.338);eq('mech_'+ax,d[mi],t*w,1e-5);eq('dc_'+ax,d[di],d[mi]/.94 if d[mi]>=0 else .90*d[mi],1e-5)
        if not (-regen-1e-7<=t<=cap+1e-7 and d[mi]<=pmax+1e-5 and abs(t)<=abs(req)+1e-7 and t*req>=-1e-7):errors.append('motor_envelope_'+ax)
        if abs(w)>16000*2*math.pi/60 and abs(t)>1e-8:errors.append('overspeed_'+ax)
    eq('axle_load_f',d[7],2000*9.81*1.48975/2.95);eq('axle_load_r',d[8],2000*9.81*1.46025/2.95)
    delta=u.steering_angle_rad;fy=(d[5]-d[3]*math.sin(delta))/math.cos(delta)
    eq('friction_f',d[9],math.hypot(d[3],fy)/(u.road_friction_coefficient*d[7]));eq('friction_r',d[10],math.hypot(d[4],d[6])/(u.road_friction_coefficient*d[8]))
    if max(d[9],d[10])>1+1e-8:errors.append('friction_envelope')
    fx=d[3]*math.cos(delta)-fy*math.sin(delta);drag=.5*1.225*(.23*2.35)*vx*abs(vx);roll=.012*2000*9.81*math.tanh(vx/.5);grade=2000*9.81*math.sin(u.road_grade_rad)
    eq('force_x',2000*(d[0]-r*vy),fx+d[4]-drag-roll-grade,1e-5);eq('force_y',2000*(d[1]+r*vx),d[5]+d[6],1e-5);eq('yaw_moment',3315*d[2],1.46025*d[5]-1.48975*d[6],1e-5)
    if post is not None:
        rates=[d[0],d[1],d[2],vx*math.cos(psi)-vy*math.sin(psi),vx*math.sin(psi)+vy*math.cos(psi),r,d[28],d[29]]
        for k in range(8):eq('euler_'+STATES[k],post[k],x[k]+.001*rates[k],1e-10)
    return errors

def run(lib,a,out):
    totals=collections.Counter();summaries=[];peaks={};first=[]
    fields='scenario repeat seed cycle slot executed_before skipped_before wake_ns scheduled_ns lateness_ns request_f request_r soc_input temp_input advice_seq advice_session advice_age_ns advice_f advice_r expected_flags flags expected_applied applied expected_f expected_r approved_f approved_r steer mu grade plant_f plant_r tick_before tick_after plant_status plant_steps outcome oracle_pass oracle_reason diag_sample_tick'.split()+['pre_'+x for x in STATES]+['post_'+x for x in STATES]+['diag_state_'+x for x in STATES]+['diag_'+x for x in DIAG]
    with (out/'trace.csv').open('w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=fields);writer.writeheader()
        for sc in a.scenario or SCENARIOS:
            count=collections.Counter()
            for rep in range(a.reps):
                g=Guardian();lib.evg_guardian_init(C.byref(g),42);p=Plant();assert lib.evg_plant_init_default(C.byref(p))==0
                if sc=='low_speed_exit':p.state[0]=.5001
                seed=a.seed+SCENARIOS.index(sc)*100000+rep;rng=random.Random(seed)
                pf=pr=0.;last_slot=last_wake=slot=completed=skips=receipt=0
                for i in range(a.cycles):
                    slot+=1
                    if sc=='skipped_slot' and i and i%17==0:slot+=2;skips+=2
                    sched=10_000_000_000+slot*PERIOD;delay=rng.randrange(0,3_000_000) if sc=='randomized' else 100_000
                    if sc in ('late_wake','late_exact','combined_fault') and i%31==0:delay=PERIOD+int(sc=='late_wake')
                    wake=sched+delay;obs=slot
                    if sc=='duplicate_slot' and i%23==1:obs=last_slot
                    if sc=='clock_regression' and i%23==1:wake=last_wake-1
                    late=max(wake-sched,0);t=Time(obs,completed,skips,wake,sched,completed*PERIOD,late,int(late>=PERIOD))
                    rf,rr,soc,temp=50.,75.,p.state[6],p.state[7];steer,mu,grade=.01,.95,0.
                    if sc=='torque_overbound':rf=rr=10000.
                    if sc in ('regen','low_speed_exit'):rf=rr=-1000.
                    if sc=='sign_reversal':rf=rr=100. if i%20<10 else -100.
                    if sc=='soc_low':soc=[.1,.1000001,.0999999][i%3]
                    if sc=='soc_high':soc=[.95,.9499999,.9500001][i%3]
                    if sc=='temp_high':temp=[60.,59.9999,60.0001][i%3]
                    if sc=='nan_front' and i%7==0:rf=math.nan
                    if sc=='inf_rear' and i%7==0:rr=math.inf
                    if sc=='nan_soc' and i%7==0:soc=math.nan
                    if sc=='soc_out' and i%7==0:soc=1.1
                    if sc=='nan_temp' and i%7==0:temp=math.nan
                    if sc=='mixed_drive_regen':rf,rr=100.,-100.
                    if sc.startswith('demand_drop'):
                        rf,rr=(150.,180.) if i%20<10 else (5.,38.)
                        if sc.endswith('negative'):rf,rr=-rf,-rr
                    if sc=='randomized':
                        rf,rr=rng.uniform(-400,400),rng.uniform(-400,400)
                        if i%43==0:rf=math.nan
                        if i%29==0:soc=-.01
                    if sc=='low_mu':mu=.05;rf=rr=10000.
                    if sc=='uphill':grade=.15
                    if sc=='downhill':grade=-.15
                    advice=None;aflag=1;ap=0;cf,cr=150.,180.
                    if sc.startswith('advice_') or sc in ('cap_drop','ttl_exact','combined_fault'):
                        advice=Advice(30.,40.,i+1,wake-1_000_000,42,1);aflag=0
                        if sc=='advice_stale':advice.receipt_monotonic_ns=wake-100_000_001;aflag=2
                        if sc=='advice_future':advice.receipt_monotonic_ns=wake+1;aflag=2
                        if sc=='advice_nan':advice.front_limit_nm=math.nan;aflag=4
                        if sc=='advice_negative':advice.rear_limit_nm=-1;aflag=4
                        if sc in ('advice_replay','advice_mutation'):
                            advice.sequence=1
                            if i:aflag=8
                            if sc=='advice_mutation':advice.front_limit_nm=31. if i%2 else 30.
                        if sc=='advice_session':advice.session=43;aflag=8
                        if sc=='advice_expiry':
                            if not i:receipt=wake
                            advice.sequence=1;advice.receipt_monotonic_ns=receipt;aflag=2 if i>10 else 0
                        if sc=='cap_drop':advice.front_limit_nm,advice.rear_limit_nm=(150.,180.) if i%20<10 else (3.,4.);rf=rr=180.
                        if sc=='ttl_exact':advice.receipt_monotonic_ns=wake-100_000_000
                        if sc=='combined_fault':advice.rear_limit_nm=-1;aflag=4
                        ap=int(aflag==0)
                        if ap:cf,cr=min(cf,advice.front_limit_nm),min(cr,advice.rear_limit_nm)
                    bad_time=obs<=last_slot or wake<last_wake or completed+skips>obs-1
                    bad_signal=not all(map(math.isfinite,(rf,rr,soc,temp))) or not 0<=soc<=1
                    if bad_time or bad_signal:flags=144 if bad_time else 16;ap=0;ef=er=0.
                    else:
                        flags=aflag|(64 if late>=PERIOD else 0)|(32 if soc<=.1 or soc>=.95 or temp>=60 else 0)
                        ef,er=(0.,0.) if flags&96 else (torque(rf,pf,cf),torque(rr,pr,cr));last_slot=obs;last_wake=wake
                    res=Result();lib.evg_guardian_step(C.byref(g),C.byref(t),rf,rr,soc,temp,C.byref(advice) if advice is not None else None,C.byref(res));err=[]
                    if res.flags!=flags or res.advice_applied!=ap:err.append('G-flags/advice')
                    if not close(res.front_nm,ef) or not close(res.rear_nm,er):err.append('G-exact-torque')
                    pf,pr=ef,er;expected_status=0
                    if i==11:
                        if sc=='invalid_mu':mu=-.1;expected_status=5
                        if sc=='invalid_steer':steer=2.;expected_status=5
                        if sc=='invalid_grade':grade=math.inf;expected_status=5
                        if sc=='invalid_plant_state':p.state[6]=math.nan;expected_status=4
                        if sc=='invalid_parameter':p.parameter[0]=-1;expected_status=3
                    u=Input(res.front_nm,res.rear_nm,steer,mu,grade);tick0=p.tick_index;pre=list(p.state);steps=status=0;output=Output();outcome='completed'
                    for j in range(10):
                        old=list(p.state);raw=bytes(p.state);tick=p.tick_index;status=lib.evg_plant_step(C.byref(p),C.byref(u),C.byref(output));d=list(output.diagnostic)
                        if status!=output.status:err.append('P-status')
                        if status:
                            if bytes(p.state)!=raw or p.tick_index!=tick:err.append('P-atomicity')
                            if status==7 and sc in ('regen','low_speed_exit','demand_drop_negative') and old[0]>=.5 and old[0]+.001*d[0]<.5 and state_valid(old):outcome='expected_low_speed_terminal'
                            elif status==expected_status and expected_status!=0:outcome='expected_fault_terminal'
                            else:err.append('P-unexpected-terminal');outcome='unexpected_terminal'
                            break
                        if expected_status:err.append('P-fault-not-rejected')
                        if p.tick_index!=tick+1 or not state_valid(p.state):err.append('P-valid-commit')
                        if list(output.state)!=old or output.tick_index!=tick:err.append('P-sample-alignment')
                        err.extend(physics(old,d,u,list(p.state),peaks));steps+=1
                    if p.tick_index!=tick0+steps:err.append('P-tick-accounting')
                    if not status and steps!=10:err.append('P-batch-accounting')
                    if err:outcome='failure';count['failed_rows']+=1
                    if err and len(first)<40:first.append([sc,rep,i,sorted(set(err))])
                    row=dict(scenario=sc,repeat=rep,seed=seed,cycle=i,slot=obs,executed_before=completed,skipped_before=skips,wake_ns=wake,scheduled_ns=sched,lateness_ns=late,request_f=rf,request_r=rr,soc_input=soc,temp_input=temp,advice_seq=advice.sequence if advice else 0,advice_session=advice.session if advice else 0,advice_age_ns=wake-advice.receipt_monotonic_ns if advice else '',advice_f=advice.front_limit_nm if advice else '',advice_r=advice.rear_limit_nm if advice else '',expected_flags=flags,flags=res.flags,expected_applied=ap,applied=res.advice_applied,expected_f=ef,expected_r=er,approved_f=res.front_nm,approved_r=res.rear_nm,steer=steer,mu=mu,grade=grade,plant_f=u.front_motor_torque_request_nm,plant_r=u.rear_motor_torque_request_nm,tick_before=tick0,tick_after=p.tick_index,plant_status=status,plant_steps=steps,outcome=outcome,oracle_pass=int(not err),oracle_reason=';'.join(sorted(set(err))),diag_sample_tick=output.tick_index)
                    row.update(zip(['pre_'+x for x in STATES],pre));row.update(zip(['post_'+x for x in STATES],list(p.state)));row.update(zip(['diag_state_'+x for x in STATES],list(output.state)));row.update(zip(['diag_'+x for x in DIAG],list(output.diagnostic)));writer.writerow(row)
                    count['rows']+=1;count['substeps']+=steps;count[outcome]+=1
                    if status:break
                    completed+=1
                else:count['full_trajectories']+=1
                count['trajectories']+=1
            summaries.append(dict(scenario=sc,**count));totals.update(count);print(sc,dict(count),flush=True)
    keys=['scenario']+sorted(set().union(*(s.keys() for s in summaries))-{'scenario'})
    with (out/'summary.csv').open('w',newline='') as f:w=csv.DictWriter(f,fieldnames=keys);w.writeheader();w.writerows(summaries)
    report={'totals':dict(totals),'scenarios':summaries,'max_abs_residuals':peaks,'first_failures':first,'verdict':'FAIL' if totals['failed_rows'] else 'PASS','scope':'host component SIL; not QNX scheduling or physical validation'}
    (out/'report.json').write_text(json.dumps(report,indent=2));print(json.dumps(report['totals']),report['verdict']);return int(bool(totals['failed_rows']))

def main():
    p=argparse.ArgumentParser();p.add_argument('--reps',type=int,default=3);p.add_argument('--cycles',type=int,default=400);p.add_argument('--seed',type=int,default=9001);p.add_argument('--out',default='evidence/sil_v2');p.add_argument('--scenario',choices=SCENARIOS,action='append');a=p.parse_args()
    if a.reps<1 or a.cycles<12:p.error('reps >=1; cycles >=12 required')
    out=pathlib.Path(a.out).resolve();
    if (out/'trace.csv').exists():p.error('trace already exists; choose a new --out directory')
    out.mkdir(parents=True,exist_ok=True);build=out/'native';build.mkdir(exist_ok=True)
    dll=build/('fi_native.dll' if os.name=='nt' else 'fi_native.so');cmd=[os.environ.get('CC','gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-pedantic','-shared']+([] if os.name=='nt' else ['-fPIC'])+['-I'+str(ROOT/'common'),str(ROOT/'src/evg_guardian.c'),str(ROOT/'src/evg_plant.c'),'-lm','-o',str(dll)]
    subprocess.run(cmd,check=True);lib=bind(C.CDLL(str(dll)))
    files=[*sorted((ROOT/'src').glob('*.c')),*sorted((ROOT/'common').glob('*.h')),pathlib.Path(__file__),ROOT/'sil/abi.py']
    (out/'manifest.json').write_text(json.dumps({'source_sha256':{str(x.relative_to(ROOT)):hashlib.sha256(x.read_bytes()).hexdigest() for x in files},'args':vars(a),'compiler_command':cmd,'python':sys.version,'platform':sys.platform},indent=2));return run(lib,a,out)
if __name__=='__main__':sys.exit(main())
