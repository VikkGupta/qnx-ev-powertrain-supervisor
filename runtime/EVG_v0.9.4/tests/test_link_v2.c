#include "evg_link.h"
#include "../reference/link_vectors.h"
#include "../reference/link_v2_vector.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
static unsigned count=0,fail=0;
#define T(name,cond) do{++count;if(!(cond)){++fail;printf("FAIL %s\n",name);}else printf("PASS %s\n",name);}while(0)
int main(void){
 evg_link_t l;evg_lease_t lease;evg_split_preference_t p;evg_dispatch_result_t auth;
 evg_observation_t o={7,11,1000000000,{1200,15,399,399,.8,25,.95,0,50,75},0};
 evg_measurement_t m={50000000,49000000,{50,75,399,399,20500,31200,53200,70,760,250000,140000},0};
 unsigned char ob[EVG_OBS_V2_BYTES],ad[EVG_ADV_BYTES];
 T("v2 encode",evg_encode_observation_v2(&o,&m,ob)&&!memcmp(ob,observation_v2_vector,sizeof ob));
 m.measurement_ns=m.model_ns;T("reject same model measurement timestamp",!evg_encode_observation_v2(&o,&m,ob));m.measurement_ns=49000000;
 m.value[0]=NAN;T("reject nonfinite",!evg_encode_observation_v2(&o,&m,ob));m.value[0]=50;
 memcpy(ad,advisory_vector,sizeof ad);evg_link_init(&l,7);l.version=2;
 T("source ring record",evg_link_record(&l,&o));T("v1 not accepted on v2 link",!evg_link_accept(&l,ad,sizeof ad,1000000001));ad[5]=2;
 T("v2 accepted",evg_link_accept(&l,ad,sizeof ad,1000000001));
 T("bounded change inclusive",evg_link_preference(&l,1000000002,1310,&p,&lease)&&p.beta==.35);
 T("bounded change outside",!evg_lease_fresh(&lease,1000000002,1310.00001));
 T("sign transition",!evg_lease_fresh(&lease,1000000002,-1200));
 T("zero transition",!evg_lease_fresh(&lease,1000000002,0));
 T("nonfinite demand",!evg_lease_fresh(&lease,1000000002,NAN));
 T("TTL inclusive",evg_lease_fresh(&lease,1100000000,1200));
 T("TTL +1 rejects",!evg_lease_fresh(&lease,1100000001,1200));
 auth=(evg_dispatch_result_t){20,30,0,0};T("expired lease zeros dispatch",evg_link_gate(&lease,1,1100000001,1200,&auth)&&auth.front_nm==0&&auth.rear_nm==0);
 ad[23]=6;T("same source higher sequence cannot refresh",!evg_link_accept(&l,ad,sizeof ad,1050000000));
 o.id=12;o.acquired=1050000000;o.value[0]=0;T("new source",evg_link_record(&l,&o));ad[31]=12;
 T("new advice",evg_link_accept(&l,ad,sizeof ad,1050000001));T("deadband",evg_link_preference(&l,1050000002,5,&p,&lease));T("deadband exit",!evg_lease_fresh(&lease,1050000002,5.0001));
 ad[23]=7;ad[79]=1;T("reserved reject",!evg_link_accept(&l,ad,sizeof ad,1050000002));
 evg_link_init(&l,7);T("v2 rejected on v1 link",!evg_link_accept(&l,ad,sizeof ad,1050000002));
 printf("Link v2: %u/%u passed\n",count-fail,count);return fail!=0;
}
