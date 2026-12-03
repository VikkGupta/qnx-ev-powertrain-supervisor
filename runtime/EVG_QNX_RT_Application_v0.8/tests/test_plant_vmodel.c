#include "evg_plant.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

static unsigned pass_count, fail_count;
#define CHECK(ID, COND) do { int ok_ = !!(COND); printf("%s %s\n",ok_?"PASS":"FAIL",ID); if(ok_)++pass_count;else ++fail_count; } while(0)
static int equal8(const double *a,const double *b) { unsigned i; for(i=0;i<8;++i)if(a[i]!=b[i])return 0;return 1; }
static int finite8(const double *a) { unsigned i;for(i=0;i<8;++i)if(!isfinite(a[i]))return 0;return 1; }
int main(void) {
 evg_plant_t p, q, invalid;
 evg_plant_output_t out;
 evg_plant_input_t u = {50.0,75.0,0.01,0.95,0.0};
 double before[8], after[8], dx[8], diagnostics[32], parameters[56], initial[8];
 int rc; unsigned i; uint64_t ticks;
 CHECK("PLANT-001-default-init", evg_plant_init_default(&p)==EVG_PLANT_OK);
 CHECK("PLANT-002-initial-tick-zero",p.tick_index==0);
 memcpy(before,p.state,sizeof before);
 CHECK("PLANT-003-valid-RHS",evg_plant_evaluate(before,&u,p.parameter,dx,diagnostics)==EVG_PLANT_OK);
 rc=evg_plant_step(&p,&u,&out);
 CHECK("PLANT-004-valid-step",rc==EVG_PLANT_OK);
 CHECK("PLANT-005-output-prestep-state",equal8(out.state,before));
 CHECK("PLANT-006-output-prestep-index",out.tick_index==0);
 CHECK("PLANT-007-one-step-index",p.tick_index==1);
 /* Independent Euler-step calculation from the public RHS interface. Does not verify physical RHS correctness. */
 { int ok=1;for(i=0;i<8;++i){double expected=before[i]+0.001*dx[i]; if(fabs(p.state[i]-expected)>1e-12*fmax(1.0,fabs(expected)))ok=0;} CHECK("PLANT-008-Euler-step-consistency",ok); }
 CHECK("PLANT-009-finite-state",finite8(p.state));
 memcpy(after,p.state,sizeof after);ticks=p.tick_index;
 u.front_motor_torque_request_nm=NAN;
 CHECK("PLANT-010-NaN-input-rejected",evg_plant_step(&p,&u,&out)==EVG_PLANT_INVALID_INPUT);
 CHECK("PLANT-011-NaN-input-state-unchanged",equal8(p.state,after)&&p.tick_index==ticks);
 u.front_motor_torque_request_nm=50.0;u.road_friction_coefficient=-1.0;
 CHECK("PLANT-012-invalid-mu-rejected",evg_plant_step(&p,&u,&out)==EVG_PLANT_INVALID_INPUT);
 CHECK("PLANT-013-invalid-mu-state-unchanged",equal8(p.state,after)&&p.tick_index==ticks);
 u.road_friction_coefficient=0.95;u.steering_angle_rad=INFINITY;
 CHECK("PLANT-014-infinite-steer-rejected",evg_plant_step(&p,&u,&out)==EVG_PLANT_INVALID_INPUT);
 CHECK("PLANT-015-infinite-steer-state-unchanged",equal8(p.state,after)&&p.tick_index==ticks);
 u.steering_angle_rad=0.01;
 memset(&invalid,0,sizeof invalid);
 CHECK("PLANT-016-uninitialized-rejected",evg_plant_step(&invalid,&u,&out)==EVG_PLANT_NOT_INITIALIZED);
 CHECK("PLANT-017-null-argument-rejected",evg_plant_step(NULL,&u,&out)==EVG_PLANT_BAD_ARGUMENT);
 evg_plant_default_parameters(parameters);evg_plant_default_initial_state(initial);
 CHECK("PLANT-018-default-parameters-valid",evg_plant_validate_parameters(parameters));
 CHECK("PLANT-019-default-state-valid",evg_plant_validate_state(initial,parameters));
 initial[EVG_X_SOC]=NAN;
 CHECK("PLANT-020-NaN-state-rejected",evg_plant_init(&q,parameters,initial)==EVG_PLANT_INVALID_STATE);
 evg_plant_default_initial_state(initial);
 parameters[0]=NAN;
 CHECK("PLANT-021-NaN-parameter-rejected",evg_plant_init(&q,parameters,initial)==EVG_PLANT_INVALID_PARAMETERS);
 CHECK("PLANT-022-repeatable-default-init",evg_plant_init_default(&q)==EVG_PLANT_OK);
 { int ok=1; for(i=0;i<1000;++i){evg_plant_output_t a,b;int ra=evg_plant_step(&p,&u,&a);int rb=evg_plant_step(&q,&u,&b); /* p starts one step ahead: not directly comparable */ if(ra!=EVG_PLANT_OK||rb!=EVG_PLANT_OK){ok=0;break;}} CHECK("PLANT-023-1000-step-execution",ok); }
 printf("EVG plant V-model tests: %u PASS, %u FAIL\n",pass_count,fail_count);
 return fail_count?1:0;
}
