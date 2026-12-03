"""Frozen campaign plan, independent of the C scenario list. Cycle indices are zero-based."""
GROUPS = {
 'INT-01': 'nominal demand_drop regen_drop sign_reverse overbound zero_demand mixed randomized',
 'INT-02': 'soc_low soc_high temp_high nan_demand inf_demand nan_soc soc_out nan_temp',
 'INT-03': 'advice_valid advice_cap_drop advice_stale advice_future advice_nan advice_negative advice_session advice_replay advice_mutate advice_expire advice_ttl_exact advice_zero_seq advice_large advice_loss advice_receipt_regress advice_expire_dispatch',
 'INT-04': 'duplicate_slot clock_regress late_diag late_strict overrun_diag overrun_strict combined_late_advice dispatch_delay',
 'INT-05': 'invalid_mu invalid_steer invalid_grade invalid_state invalid_param low_speed regen partial_fault',
 'INT-06': 'low_mu grade_up grade_down overspeed plant_soc_dis plant_soc_chg plant_temp_derate plant_hot max_steer',
}
PLAN = {name:dict(requirement=req,seconds=4 if name=='regen' else 1,mode='strict' if name.endswith('_strict') else 'diagnostic') for req,names in GROUPS.items() for name in names.split()}
GUARD_STOP={'nan_demand','inf_demand','nan_soc','soc_out','nan_temp','duplicate_slot','clock_regress'}
PLANT_STOP={'invalid_mu':5,'invalid_steer':5,'invalid_grade':5,'invalid_state':4,'invalid_param':3,'low_speed':7,'regen':7,'partial_fault':5}
TIMING_FAULT={'late_diag','late_strict','overrun_diag','overrun_strict','combined_late_advice','dispatch_delay','advice_expire_dispatch'}
ALWAYS={'overbound','mixed','regen','low_speed','low_mu','grade_up','grade_down','randomized','overspeed','advice_valid','advice_expire','advice_large'}
