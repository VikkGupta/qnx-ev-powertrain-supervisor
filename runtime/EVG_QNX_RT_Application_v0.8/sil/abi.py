import ctypes as C
class Time(C.Structure):
    _fields_=[('release_slot',C.c_uint64),('executed_batches',C.c_uint64),('skipped_slots',C.c_uint64),('wake_monotonic_ns',C.c_uint64),('scheduled_monotonic_ns',C.c_uint64),('simulated_time_ns',C.c_uint64),('release_lateness_ns',C.c_uint64),('full_period_late',C.c_int)]
class Advice(C.Structure):
    _fields_=[('front_limit_nm',C.c_double),('rear_limit_nm',C.c_double),('sequence',C.c_uint64),('receipt_monotonic_ns',C.c_uint64),('session',C.c_uint32),('present',C.c_int)]
class Result(C.Structure):
    _fields_=[('front_nm',C.c_double),('rear_nm',C.c_double),('flags',C.c_uint32),('advice_applied',C.c_int)]
class Guardian(C.Structure):
    _fields_=[('previous_front_nm',C.c_double),('previous_rear_nm',C.c_double),('last_sequence',C.c_uint64),('last_receipt_ns',C.c_uint64),('latched_front_limit_nm',C.c_double),('latched_rear_limit_nm',C.c_double),('last_release_slot',C.c_uint64),('last_wake_ns',C.c_uint64),('session',C.c_uint32),('initialized',C.c_int)]
class Input(C.Structure):
    _fields_=[('front_motor_torque_request_nm',C.c_double),('rear_motor_torque_request_nm',C.c_double),('steering_angle_rad',C.c_double),('road_friction_coefficient',C.c_double),('road_grade_rad',C.c_double)]
class Plant(C.Structure):
    _fields_=[('parameter',C.c_double*56),('state',C.c_double*8),('tick_index',C.c_uint64),('initialized',C.c_uint32)]
class Output(C.Structure):
    _fields_=[('state',C.c_double*8),('diagnostic',C.c_double*32),('tick_index',C.c_uint64),('status',C.c_uint32)]
def bind(lib):
    lib.evg_guardian_init.argtypes=[C.POINTER(Guardian),C.c_uint32]
    lib.evg_guardian_step.argtypes=[C.POINTER(Guardian),C.POINTER(Time),C.c_double,C.c_double,C.c_double,C.c_double,C.POINTER(Advice),C.POINTER(Result)]
    lib.evg_guardian_step.restype=C.c_uint32
    lib.evg_plant_init_default.argtypes=[C.POINTER(Plant)];lib.evg_plant_init_default.restype=C.c_int
    lib.evg_plant_step.argtypes=[C.POINTER(Plant),C.POINTER(Input),C.POINTER(Output)];lib.evg_plant_step.restype=C.c_int
    lib.evg_guardian_init.restype=None
    return lib
