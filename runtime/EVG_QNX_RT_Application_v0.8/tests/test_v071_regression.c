/* Black-box regression: no private helpers or RHS-derived expected values. */
#include "evg_guardian.h"
#include "evg_plant.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
static unsigned pass,fail;
#define CHECK(id,x) do {int ok=(x); printf("%s %s\n",id,ok?"PASS":"FAIL"); if(ok)++pass;else ++fail;}while(0)
static evg_guard_result_t step(evg_guardian_t *g,unsigned slot,double f,double r,const evg_guard_advice_t *a){
 evg_guardian_time_snapshot_t t; evg_guard_result_t o;
 evg_guardian_make_time_snapshot(slot,slot-1,0,slot*UINT64_C(10000000),slot*UINT64_C(10000000),UINT64_C(10000000),&t);
 evg_guardian_step(g,&t,f,r,.8,25,a,&o);return o;
}
int main(void){
 evg_guardian_t g;evg_guard_result_t o;unsigned i;evg_plant_t p;evg_plant_output_t out;
 evg_plant_input_t u={-150,-180,0,.95,0};double before[8];uint64_t tick;int rc;
 evg_guardian_init(&g,42);for(i=1;i<=9;i++)o=step(&g,i,150,180,NULL);
 CHECK("G-R01-precondition",o.front_nm==150&&o.rear_nm==180);
 o=step(&g,10,5,38,NULL);CHECK("G-R01-positive-drop",o.front_nm==5&&o.rear_nm==38);
 evg_guardian_init(&g,42);for(i=1;i<=9;i++)o=step(&g,i,-150,-180,NULL);
 o=step(&g,10,-5,-38,NULL);CHECK("G-R02-negative-drop",o.front_nm==-5&&o.rear_nm==-38);
 o=step(&g,11,100,100,NULL);CHECK("G-R03-sign-reversal",o.front_nm==0&&o.rear_nm==0);
 o=step(&g,12,100,100,NULL);CHECK("G-R04-rise",o.front_nm==20&&o.rear_nm==20);
 {evg_guard_advice_t a={3,4,1,UINT64_C(130000000),42,1};o=step(&g,13,100,100,&a);CHECK("G-R05-new-cap",o.front_nm==3&&o.rear_nm==4&&o.advice_applied);}
 o=step(&g,14,0,0,NULL);CHECK("G-R06-zero",o.front_nm==0&&o.rear_nm==0);
 o=step(&g,15,NAN,0,NULL);CHECK("G-R07-input-not-time",o.flags==EVG_GUARD_BAD_BASE&&o.front_nm==0&&o.rear_nm==0);
 evg_plant_init_default(&p);p.state[0]=.5001;memcpy(before,p.state,sizeof before);tick=p.tick_index;
 rc=evg_plant_step(&p,&u,&out);
 CHECK("P-R01-domain-exit-status",rc==7&&out.status==7);
 CHECK("P-R02-atomic-reject",memcmp(before,p.state,sizeof before)==0&&p.tick_index==tick);
 CHECK("P-R03-valid-committed-state",evg_plant_validate_state(p.state,p.parameter));
 evg_plant_init_default(&p);p.parameter[0]=-1;memcpy(before,p.state,sizeof before);tick=p.tick_index;
 rc=evg_plant_step(&p,&u,&out);CHECK("P-R04-invalid-parameter",rc==EVG_PLANT_INVALID_PARAMETERS&&out.status==EVG_PLANT_INVALID_PARAMETERS);
 CHECK("P-R05-invalid-parameter-atomic",memcmp(before,p.state,sizeof before)==0&&p.tick_index==tick);
 printf("Regression %u PASS %u FAIL\n",pass,fail);return fail?1:0;
}
