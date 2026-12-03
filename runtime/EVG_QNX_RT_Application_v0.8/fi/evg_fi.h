/* Test-build-only instrumentation. Included by app after runtime definitions.
 * No file I/O, allocation or formatting in the loop. Never deploy to actuators. */
#include <math.h>
#define FI_MAX_STEPS (EVG_RT_MAX_CYCLES * EVG_SUBSTEPS_PER_CYCLE)
#define FI_TRIGGER 10u
#define FI_PERIOD UINT64_C(10000000)
#define FI_TTL UINT64_C(100000000)
static const char *const fi_names[] = {
 "nominal", "demand_drop", "regen_drop", "sign_reverse", "overbound", "zero_demand", "mixed", "soc_low", "soc_high", "temp_high", "nan_demand", "inf_demand", "nan_soc", "soc_out", "nan_temp", "advice_valid", "advice_cap_drop", "advice_stale", "advice_future", "advice_nan", "advice_negative", "advice_session", "advice_replay", "advice_mutate", "advice_expire", "advice_ttl_exact", "advice_zero_seq", "advice_large", "advice_loss", "duplicate_slot", "clock_regress", "late_diag", "late_strict", "overrun_diag", "overrun_strict", "combined_late_advice", "invalid_mu", "invalid_steer", "invalid_grade", "invalid_state", "invalid_param", "low_speed", "regen", "low_mu", "grade_up", "grade_down", "randomized", "overspeed", "partial_fault", "advice_receipt_regress", "plant_soc_dis", "plant_soc_chg", "plant_temp_derate", "plant_hot", "max_steer", "dispatch_delay", "advice_expire_dispatch"
};
static const char *fi_scenario = "nominal";
static const char *fi_prefix = NULL;
static unsigned fi_seed = 1u;
static uint64_t fi_latched_receipt = 0u;
static int fi_is(const char *s) { return strcmp(fi_scenario,s)==0; }
static int fi_known(const char *s) { size_t k; for(k=0;k<sizeof(fi_names)/sizeof(fi_names[0]);++k) if(!strcmp(s,fi_names[k])) return 1; return 0; }
typedef struct {
 uint64_t slot, batch, skipped, scheduled, wake, start, decision, finish, skipped_after, tick_before, tick_after;
 evg_guardian_time_snapshot_t t;
 double rf,rr,soc,temp; evg_guard_advice_t a; evg_guard_result_t g;
 int injected, delay, called, completed, terminal, strict_stop;
 unsigned steps;
} fi_release_t;
typedef struct {
 uint64_t slot, tick_before, tick_after, sample_tick, dispatch_ns;
 unsigned sub, status, output_status;
 evg_plant_input_t u;
 double pre[8],post[8],sample[8],d[32];
 double mass; unsigned initialized;
} fi_step_t;
static fi_release_t fi_releases[EVG_RT_MAX_RELEASE_SAMPLES];
static fi_step_t fi_steps[FI_MAX_STEPS];
static size_t fi_nr,fi_ns;
static fi_release_t *fi_row;
static void fi_delay(void) { struct timespec req={0,25000000L},rem; while(nanosleep(&req,&rem)!=0 && errno==EINTR && !g_stop_requested) req=rem; }
static int fi_wake_delay(size_t n) { return n==FI_TRIGGER && (fi_is("late_diag")||fi_is("late_strict")||fi_is("combined_late_advice")); }
static int fi_dispatch_delay(size_t n) { return n==FI_TRIGGER && (fi_is("dispatch_delay")||fi_is("advice_expire_dispatch")); }
static int fi_work_delay(size_t n) { return n==FI_TRIGGER && (fi_is("overrun_diag")||fi_is("overrun_strict")); }
static void fi_begin(uint64_t slot,size_t n,uint64_t skipped,uint64_t sched,uint64_t wake,uint64_t tick) {
 fi_row=&fi_releases[fi_nr++]; fi_row->slot=slot; fi_row->batch=n; fi_row->skipped=skipped; fi_row->scheduled=sched; fi_row->wake=wake; fi_row->tick_before=fi_row->tick_after=tick; fi_row->skipped_after=skipped;
 if(fi_wake_delay(n)) {fi_row->injected=1;fi_row->delay=1;}
}
static void fi_inputs(size_t n,evg_plant_t *p,evg_plant_input_t *u,evg_guardian_time_snapshot_t *t, const evg_guardian_t *g) {
 fi_release_t *r=fi_row; int at=n==FI_TRIGGER; int after=n>=FI_TRIGGER;
 r->rf=50.;r->rr=75.;r->soc=p->state[6];r->temp=p->state[7];
 u->steering_angle_rad=.01;u->road_friction_coefficient=.95;u->road_grade_rad=0.;
 if(fi_is("demand_drop")||fi_is("regen_drop")||fi_is("sign_reverse")||fi_is("zero_demand")) {
  r->rf=150.;r->rr=180.;
  if(fi_is("regen_drop")){r->rf=-150.;r->rr=-180.;}
  if(after){r->injected=at; if(fi_is("demand_drop")){r->rf=5.;r->rr=38.;} else if(fi_is("regen_drop")){r->rf=-5.;r->rr=-38.;} else if(fi_is("sign_reverse")){r->rf=-50.;r->rr=-75.;} else r->rf=r->rr=0.;}
 }
 if(fi_is("overbound")){r->rf=r->rr=10000.;r->injected=1;}
 if(fi_is("mixed")){r->rf=100.;r->rr=-100.;r->injected=1;}
 if(fi_is("regen")||fi_is("low_speed")){r->rf=r->rr=-1000.;r->injected=1;}
 if(fi_is("low_mu")){u->road_friction_coefficient=.05;r->rf=r->rr=10000.;r->injected=1;}
 if(fi_is("grade_up")){u->road_grade_rad=.15;r->injected=1;}
 if(fi_is("grade_down")){u->road_grade_rad=-.15;r->injected=1;}
 if(fi_is("randomized")){r->rf=(double)((n*73u+fi_seed*17u)%801u)-400.;r->rr=(double)((n*131u+fi_seed*29u)%801u)-400.;u->road_friction_coefficient=.25+.1*(double)((n+fi_seed)%10u);r->injected=1;}
 if(fi_is("overspeed")||fi_is("plant_soc_dis")||fi_is("plant_temp_derate")||fi_is("plant_hot")){r->rf=150.;r->rr=180.;r->injected=1;}
 if(fi_is("plant_soc_chg")){r->rf=r->rr=-1000.;r->injected=1;}
 if(fi_is("max_steer")){u->steering_angle_rad=.5;r->injected=1;}
 if(fi_is("soc_low") && n>=10 && n<=12){r->soc=n==10?.1:n==11?.0999999:.1000001;r->injected=1;}
 if(fi_is("soc_high") && n>=10 && n<=12){r->soc=n==10?.95:n==11?.9500001:.9499999;r->injected=1;}
 if(fi_is("temp_high") && n>=10 && n<=12){r->temp=n==10?60.:n==11?60.0001:59.9999;r->injected=1;}
 if(at){
  if(fi_is("soc_low")){r->soc=.1;r->injected=1;}
  if(fi_is("soc_high")){r->soc=.95;r->injected=1;}
  if(fi_is("temp_high")){r->temp=60.;r->injected=1;}
  if(fi_is("nan_demand")){r->rf=NAN;r->injected=1;}
  if(fi_is("inf_demand")){r->rr=INFINITY;r->injected=1;}
  if(fi_is("nan_soc")){r->soc=NAN;r->injected=1;}
  if(fi_is("soc_out")){r->soc=1.1;r->injected=1;}
  if(fi_is("nan_temp")){r->temp=NAN;r->injected=1;}
  if(fi_is("duplicate_slot")){t->release_slot=g->last_release_slot;r->injected=1;}
  if(fi_is("clock_regress")){t->wake_monotonic_ns=g->last_wake_ns?g->last_wake_ns-1:0;r->injected=1;}
  if(fi_is("invalid_mu")){u->road_friction_coefficient=-.1;r->injected=1;}
  if(fi_is("invalid_steer")){u->steering_angle_rad=2.;r->injected=1;}
  if(fi_is("invalid_grade")){u->road_grade_rad=INFINITY;r->injected=1;}
  /* State corruption is downstream of guardian sampling, deliberately tests plant guard. */
  if(fi_is("invalid_state")){p->state[1]=NAN;r->injected=1;}
  if(fi_is("invalid_param")){p->parameter[0]=-1.;r->injected=1;}
  if(fi_is("partial_fault")){r->injected=1;}
 }
 if(strncmp(fi_scenario,"advice_",7)==0 || fi_is("combined_late_advice")) {
  evg_guard_advice_t *a=&r->a;
  a->present=1;a->session=1u;a->sequence=n+1u;a->receipt_monotonic_ns=t->wake_monotonic_ns;a->front_limit_nm=30.;a->rear_limit_nm=40.;
  if(fi_is("advice_cap_drop")){r->rf=150.;r->rr=180.;a->front_limit_nm=after?3.:150.;a->rear_limit_nm=after?4.:180.;}
  if(fi_is("advice_expire")){if(n==0)fi_latched_receipt=t->wake_monotonic_ns;a->sequence=1;a->receipt_monotonic_ns=fi_latched_receipt;}
  /* Loss for ten executed batches, then a fresh message restores advice. */
  if(fi_is("advice_loss") && after && n<FI_TRIGGER+10u)a->present=0;
  if(fi_is("advice_large")){a->front_limit_nm=a->rear_limit_nm=10000.;r->rf=r->rr=10000.;}
  if(fi_is("advice_valid")||fi_is("advice_expire")||fi_is("advice_large"))r->injected=1;
  if(at){r->injected=1;
   if(fi_is("advice_stale"))a->receipt_monotonic_ns=t->wake_monotonic_ns-FI_TTL-1;
   if(fi_is("advice_expire_dispatch"))a->receipt_monotonic_ns=t->wake_monotonic_ns-UINT64_C(90000000);
   if(fi_is("advice_ttl_exact"))a->receipt_monotonic_ns=t->wake_monotonic_ns-FI_TTL;
   if(fi_is("advice_future"))a->receipt_monotonic_ns=t->wake_monotonic_ns+1;
   if(fi_is("advice_nan"))a->front_limit_nm=NAN;
   if(fi_is("advice_negative")||fi_is("combined_late_advice"))a->rear_limit_nm=-1.;
   if(fi_is("advice_session"))a->session=2;
   if(fi_is("advice_zero_seq"))a->sequence=0;
   if(fi_is("advice_replay"))a->sequence=g->last_sequence-1;
   if(fi_is("advice_mutate")){a->sequence=g->last_sequence;a->receipt_monotonic_ns=g->last_receipt_ns;a->front_limit_nm=31.;}
   if(fi_is("advice_receipt_regress"))a->receipt_monotonic_ns=g->last_receipt_ns-1;
  }
  /* TTL exact/stale: avoid conflating age test with receipt regression by no earlier advice. */
  if((fi_is("advice_stale")||fi_is("advice_ttl_exact")||fi_is("advice_expire_dispatch")) && !after)a->present=0;
 }
 r->t=*t;
}
static uint64_t fi_now(void) { struct timespec ts; if(clock_gettime(CLOCK_MONOTONIC,&ts)!=0 || ts.tv_sec<0 || ts.tv_nsec<0) return 0; return (uint64_t)ts.tv_sec*UINT64_C(1000000000)+(uint64_t)ts.tv_nsec; }
static int fi_plant_call(evg_plant_t *p,evg_plant_input_t *u,evg_plant_output_t *o,unsigned sub) {
 fi_step_t *s; int rc;
 if(fi_ns>=FI_MAX_STEPS) return EVG_PLANT_BAD_ARGUMENT;
 if(fi_is("partial_fault") && fi_row->batch==FI_TRIGGER && sub==5u)u->road_friction_coefficient=-.1;
 s=&fi_steps[fi_ns++];s->slot=fi_row->slot;s->sub=sub;s->tick_before=p->tick_index;s->u=*u;s->mass=p->parameter[0];s->initialized=p->initialized;memcpy(s->pre,p->state,sizeof(s->pre));
 s->dispatch_ns=fi_now();
 rc=evg_plant_step(p,u,o);
 s->status=(unsigned)rc;s->output_status=o->status;s->sample_tick=o->tick_index;s->tick_after=p->tick_index;memcpy(s->post,p->state,sizeof(s->post));memcpy(s->sample,o->state,sizeof(s->sample));memcpy(s->d,o->diagnostic,sizeof(s->d));
 fi_row->tick_after=p->tick_index; if(!rc)++fi_row->steps; else fi_row->terminal=rc;
 return rc;
}
#define FI_U(x) ((unsigned long long)(x))
static int fi_export(int runtime_error,int stopped,size_t cycles,size_t accounted,uint64_t missed,uint64_t misses,uint64_t overruns,uint64_t tick,unsigned requested,int mode) {
 char path[1024]; FILE *f; size_t k,j; int ok=1;
 snprintf(path,sizeof(path),"%s_release.csv",fi_prefix);f=fopen(path,"w");if(!f)return 0;
 fprintf(f,"slot,batch,skipped,scheduled,wake,start,decision,finish,skipped_after,tick_before,tick_after,t_slot,t_batches,t_skipped,t_wake,t_sched,t_sim,t_late,t_full,request_f,request_r,soc,temp,advice_present,seq,receipt,session,cap_f,cap_r,approved_f,approved_r,flags,applied,injected,delay,called,completed,terminal,strict_stop,steps\n");
 for(k=0;k<fi_nr;++k){const fi_release_t *r=&fi_releases[k];const evg_guardian_time_snapshot_t *t=&r->t;
  fprintf(f,"%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%d,%.17g,%.17g,%.17g,%.17g,%d,%llu,%llu,%u,%.17g,%.17g,%.17g,%.17g,%u,%d,%d,%d,%d,%d,%d,%d,%u\n",FI_U(r->slot),FI_U(r->batch),FI_U(r->skipped),FI_U(r->scheduled),FI_U(r->wake),FI_U(r->start),FI_U(r->decision),FI_U(r->finish),FI_U(r->skipped_after),FI_U(r->tick_before),FI_U(r->tick_after),FI_U(t->release_slot),FI_U(t->executed_batches),FI_U(t->skipped_slots),FI_U(t->wake_monotonic_ns),FI_U(t->scheduled_monotonic_ns),FI_U(t->simulated_time_ns),FI_U(t->release_lateness_ns),t->full_period_late,r->rf,r->rr,r->soc,r->temp,r->a.present,FI_U(r->a.sequence),FI_U(r->a.receipt_monotonic_ns),r->a.session,r->a.front_limit_nm,r->a.rear_limit_nm,r->g.front_nm,r->g.rear_nm,r->g.flags,r->g.advice_applied,r->injected,r->delay,r->called,r->completed,r->terminal,r->strict_stop,r->steps);
 } if(ferror(f))ok=0;if(fclose(f))ok=0;
 snprintf(path,sizeof(path),"%s_steps.csv",fi_prefix);f=fopen(path,"w");if(!f)return 0;
 fprintf(f,"slot,sub,tick_before,tick_after,sample_tick,dispatch_ns,status,output_status,plant_f,plant_r,steer,mu,grade,mass,initialized");
 for(j=0;j<8;++j)fprintf(f,",pre%zu",j);
 for(j=0;j<8;++j)fprintf(f,",post%zu",j);
 for(j=0;j<8;++j)fprintf(f,",sample%zu",j);
 for(j=0;j<32;++j)fprintf(f,",d%zu",j);
 fputc('\n',f);
 for(k=0;k<fi_ns;++k){const fi_step_t *s=&fi_steps[k];fprintf(f,"%llu,%u,%llu,%llu,%llu,%llu,%u,%u,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%u",FI_U(s->slot),s->sub,FI_U(s->tick_before),FI_U(s->tick_after),FI_U(s->sample_tick),FI_U(s->dispatch_ns),s->status,s->output_status,s->u.front_motor_torque_request_nm,s->u.rear_motor_torque_request_nm,s->u.steering_angle_rad,s->u.road_friction_coefficient,s->u.road_grade_rad,s->mass,s->initialized);
  for(j=0;j<8;++j)fprintf(f,",%.17g",s->pre[j]);
  for(j=0;j<8;++j)fprintf(f,",%.17g",s->post[j]);
  for(j=0;j<8;++j)fprintf(f,",%.17g",s->sample[j]);
  for(j=0;j<32;++j)fprintf(f,",%.17g",s->d[j]);
  fputc('\n',f);
 }if(ferror(f))ok=0;if(fclose(f))ok=0;
 snprintf(path,sizeof(path),"%s_meta.csv",fi_prefix);f=fopen(path,"w");if(!f)return 0;
 fprintf(f,"scenario,seed,requested,mode,runtime_error,stopped,cycles,accounted,missed,miss_wakes,overruns,tick,releases,attempts\n%s,%u,%u,%d,%d,%d,%zu,%zu,%llu,%llu,%llu,%llu,%zu,%zu\n",fi_scenario,fi_seed,requested,mode,runtime_error,stopped,cycles,accounted,FI_U(missed),FI_U(misses),FI_U(overruns),FI_U(tick),fi_nr,fi_ns);
 if(ferror(f))ok=0;
 if(fclose(f))ok=0;
 return ok;
}
