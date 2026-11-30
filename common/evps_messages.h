#ifndef EVPS_MESSAGES_H
#define EVPS_MESSAGES_H

#include <stdint.h>
#include <sys/iofunc.h>

#include "evps_model.h"

#define EVPS_PROTOCOL_VERSION 3u

/* Application message types are outside QNX's reserved I/O message range. */
#define EVPS_MSG_LIMITS_REQUEST ((uint16_t)(_IO_MAX + 1u))
#define EVPS_MSG_LIMITS_REPLY   ((uint16_t)(_IO_MAX + 2u))
#define EVPS_MSG_SUPERVISOR_REQ ((uint16_t)(_IO_MAX + 3u))
#define EVPS_MSG_SUPERVISOR_REP ((uint16_t)(_IO_MAX + 4u))
#define EVPS_MSG_TORQUE_ACCEPT_REQUEST ((uint16_t)(_IO_MAX + 5u))
#define EVPS_MSG_TORQUE_ACCEPT_REPLY   ((uint16_t)(_IO_MAX + 6u))

#define EVPS_SERVICE_LIMITS     "evps_powertrain_limits"
#define EVPS_SERVICE_SUPERVISOR "evps_vehicle_supervisor"

#define EVPS_SOURCE_PLANT       1u
#define EVPS_SOURCE_LIMITS      2u
#define EVPS_SOURCE_SUPERVISOR  3u

#define EVPS_DEFAULT_CYCLES       100u
#define EVPS_LOG_EVERY             10u
#define EVPS_LOGICAL_DT_S        0.01f
#define EVPS_MAX_SAMPLE_AGE_NS 500000000ULL

/* Fault flags returned by the vehicle supervisor. */
#define EVPS_FAULT_INVALID_DATA       (1u << 0)
#define EVPS_FAULT_STALE_DATA         (1u << 1)
#define EVPS_FAULT_INVALID_LIMITS     (1u << 2)
#define EVPS_FAULT_BATTERY_HOT        (1u << 3)
#define EVPS_FAULT_BATTERY_VOLTAGE    (1u << 4)
#define EVPS_FAULT_LOW_SOC            (1u << 5)
#define EVPS_FAULT_MOTOR_HOT          (1u << 6)

#define EVPS_LIMIT_BATTERY_DERATED    (1u << 0)
#define EVPS_LIMIT_MOTOR_DERATED      (1u << 1)
#define EVPS_LIMIT_LOW_SOC_DERATED    (1u << 2)
#define EVPS_LIMIT_INVALID_MEASUREMENT (1u << 3)
#define EVPS_LIMIT_POWER_CAPPED         (1u << 4)

typedef enum {
    EVPS_MODE_NORMAL = 0,
    EVPS_MODE_DEGRADED = 1,
    EVPS_MODE_SAFE = 2
} evps_mode_t;

/* Every application request/reply begins with this fixed-width header. */
typedef struct {
    uint16_t type;
    uint16_t version;
    uint32_t sequence;
    uint64_t timestamp_ns; /* CLOCK_MONOTONIC timestamp of the sample */
    uint32_t message_size;
    uint32_t source_id;
} evps_message_header_t;

/* Sensor-facing values only. Hidden plant ground truth is never sent here. */
typedef struct {
    float dt_s;
    float vehicle_speed_mps;
    float accelerator_0_1;
    float brake_0_1;
    float battery_soc_0_1;
    float battery_voltage_v;
    float battery_current_a; /* Positive means battery discharge. */
    float battery_terminal_power_w; /* Vterminal * I; positive means discharge. */
    float battery_temperature_reported_c;
    float motor_speed_rad_s;
    float motor_mechanical_power_w; /* Motor shaft torque * speed; positive propulsion. */
    float motor_temperature_c;
    float requested_motor_torque_nm; /* Positive propulsion request only; regen is not implemented. */
} evps_measurement_t;

typedef struct {
    evps_message_header_t header;
    evps_measurement_t measurement;
} evps_limits_request_t;

typedef struct {
    evps_message_header_t header;
    float max_drive_torque_nm;
    float max_regen_torque_nm; /* Reserved; regenerative braking is not implemented. */
    float max_discharge_power_w;
    float max_charge_power_w;  /* Reserved; regenerative charging is not implemented. */
    uint32_t limit_flags;
} evps_limits_reply_t;

typedef struct {
    evps_message_header_t header;
    evps_measurement_t measurement;
    evps_limits_reply_t limits;
} evps_supervisor_request_t;

/* Supervisor-side diagnostic report; all values are calculated from the
 * sensor-visible measurement structure, never from plant ground truth. */
typedef struct {
    float estimated_battery_temperature_c;
    float thermal_residual_c;              /* reported temperature - estimate */
    float voltage_model_residual_v;        /* measured V - observer-predicted V */
    float terminal_power_residual_w;       /* reported P - measured V*I */
    float power_conversion_residual_w;     /* measured Pm - eta*Pterminal */
    float soc_current_residual_0_1;         /* measured delta SOC - coulomb delta */
    uint32_t immediate_flags;
    uint32_t persistent_flags;             /* threshold exceeded 3 consecutive samples */
    uint32_t observer_valid;
    uint32_t sample_sequence;
} evps_integrity_report_t;

typedef struct {
    evps_message_header_t header;
    float requested_torque_nm;
    float permitted_torque_nm;
    uint32_t mode;
    uint32_t fault_flags;
    evps_integrity_report_t integrity;
} evps_supervisor_reply_t;

typedef struct {
    evps_message_header_t header;
    evps_measurement_t measurement;
    float supervisor_permitted_torque_nm;
} evps_torque_accept_request_t;

typedef struct {
    evps_message_header_t header;
    float supervisor_permitted_torque_nm;
    float locally_accepted_torque_nm;
    float local_max_torque_nm;
    uint32_t clamp_applied;
    uint32_t limit_flags;
} evps_torque_accept_reply_t;

static inline int evps_float_is_finite(float value)
{
    return (value == value) && (value <= 3.402823466e+38F) &&
           (value >= -3.402823466e+38F);
}

static inline int evps_measurement_is_valid(const evps_measurement_t *m)
{
    if (m == 0) {
        return 0;
    }

    if (!evps_float_is_finite(m->dt_s) ||
        !evps_float_is_finite(m->vehicle_speed_mps) ||
        !evps_float_is_finite(m->accelerator_0_1) ||
        !evps_float_is_finite(m->brake_0_1) ||
        !evps_float_is_finite(m->battery_soc_0_1) ||
        !evps_float_is_finite(m->battery_voltage_v) ||
        !evps_float_is_finite(m->battery_current_a) ||
        !evps_float_is_finite(m->battery_terminal_power_w) ||
        !evps_float_is_finite(m->battery_temperature_reported_c) ||
        !evps_float_is_finite(m->motor_speed_rad_s) ||
        !evps_float_is_finite(m->motor_mechanical_power_w) ||
        !evps_float_is_finite(m->motor_temperature_c) ||
        !evps_float_is_finite(m->requested_motor_torque_nm)) {
        return 0;
    }

    if (m->dt_s <= 0.0f || m->dt_s > 0.1f ||
        m->vehicle_speed_mps < 0.0f || m->vehicle_speed_mps > 80.0f ||
        m->accelerator_0_1 < 0.0f || m->accelerator_0_1 > 1.0f ||
        m->brake_0_1 < 0.0f || m->brake_0_1 > 1.0f ||
        m->battery_soc_0_1 < 0.0f || m->battery_soc_0_1 > 1.0f ||
        m->battery_voltage_v < 200.0f || m->battery_voltage_v > 500.0f ||
        m->battery_current_a < 0.0f || m->battery_current_a > 500.0f ||
        m->battery_terminal_power_w < 0.0f ||
        m->battery_terminal_power_w > (EVPS_MAX_BATTERY_POWER_W * 1.10f) ||
        m->battery_temperature_reported_c < -40.0f ||
        m->battery_temperature_reported_c > 150.0f ||
        m->motor_speed_rad_s < 0.0f || m->motor_speed_rad_s > 2500.0f ||
        m->motor_mechanical_power_w < 0.0f ||
        m->motor_mechanical_power_w > (EVPS_MAX_BATTERY_POWER_W * 1.10f) ||
        m->motor_temperature_c < -40.0f || m->motor_temperature_c > 220.0f ||
        m->requested_motor_torque_nm < 0.0f ||
        m->requested_motor_torque_nm > EVPS_MAX_MOTOR_TORQUE_NM) {
        return 0;
    }

    return 1;
}

static inline const char *evps_mode_name(uint32_t mode)
{
    switch (mode) {
    case EVPS_MODE_NORMAL: return "NORMAL";
    case EVPS_MODE_DEGRADED: return "DEGRADED";
    case EVPS_MODE_SAFE: return "SAFE";
    default: return "UNKNOWN";
    }
}

#endif /* EVPS_MESSAGES_H */
