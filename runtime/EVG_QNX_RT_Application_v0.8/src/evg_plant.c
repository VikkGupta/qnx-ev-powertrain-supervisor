#include "evg_plant.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define EVG_PI 3.14159265358979323846264338327950288
#define EVG_EPS 1.0e-12

/* Parameter vector indices: zero-based equivalent of MATLAB p(1..56). */
enum {
    P_M=0, P_IZ, P_A, P_B, P_L, P_RW, P_G, P_RHO_AIR, P_CDA, P_CRR,
    P_CF, P_CR, P_IF, P_IR, P_ETA_GEAR, P_TPK_F, P_TREGEN_F, P_PPK_F,
    P_WMAX_F, P_ETA_MOT_F, P_ETA_REG_F, P_TPK_R, P_TREGEN_R, P_PPK_R,
    P_WMAX_R, P_ETA_MOT_R, P_ETA_REG_R, P_OCV0, P_OCV50, P_OCV100,
    P_Q_AH, P_R25, P_R_TEMP_COEFF, P_IDIS_MAX, P_ICHG_MAX, P_PDIS_MAX,
    P_PCHG_MAX, P_CTH, P_UA, P_TAMB, P_PAUX, P_SOC_MIN, P_SOC_MAX,
    P_T_DERATE, P_T_SAFE, P_V_NOM, P_VX_MIN, P_STEER_MAX, P_MU_MIN,
    P_MU_MAX, P_GRADE_MAX, P_T_MIN, P_T_MAX, P_VX_MAX, P_VY_ABS_MAX,
    P_YAW_ABS_MAX
};

static int finite_array(const double *v, size_t n)
{
    size_t i;
    if (v == NULL) return 0;
    for (i = 0; i < n; ++i) if (!isfinite(v[i])) return 0;
    return 1;
}

static double clampd(double x, double lo, double hi)
{
    return fmin(fmax(x, lo), hi);
}

void evg_plant_default_parameters(double p[EVG_PLANT_PARAMETER_COUNT])
{
    static const double defaults[EVG_PLANT_PARAMETER_COUNT] = {
        2000.0, 3315.0, 1.46025, 1.48975, 2.95, 0.338, 9.81,
        1.225, 0.23 * 2.35, 0.012, 140000.0, 140000.0,
        9.0, 9.0, 0.97, 200.0, 160.0, 90000.0,
        16000.0 * 2.0 * EVG_PI / 60.0, 0.94, 0.90,
        280.0, 220.0, 135000.0, 16000.0 * 2.0 * EVG_PI / 60.0,
        0.94, 0.90, 620.0, 713.0, 806.0, 120.0, 0.035, 0.006,
        360.0, 200.0, 250000.0, 140000.0, 450000.0, 100.0,
        25.0, 1500.0, 0.05, 0.95, 50.0, 60.0, 700.0,
        0.50, 0.50, 0.05, 1.50, 0.15, -40.0, 120.0,
        80.0, 40.0, 5.0
    };
    if (p != NULL) memcpy(p, defaults, sizeof(defaults));
}

void evg_plant_default_initial_state(double x0[EVG_PLANT_STATE_COUNT])
{
    static const double initial[EVG_PLANT_STATE_COUNT] =
        {15.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.80, 25.0};
    if (x0 != NULL) memcpy(x0, initial, sizeof(initial));
}

int evg_plant_validate_parameters(const double p[EVG_PLANT_PARAMETER_COUNT])
{
    if (!finite_array(p, EVG_PLANT_PARAMETER_COUNT)) return 0;
    if (p[P_M] <= 0.0 || p[P_IZ] <= 0.0 || p[P_A] <= 0.0 ||
        p[P_B] <= 0.0 || p[P_L] <= 0.0 || p[P_RW] <= 0.0 || p[P_G] <= 0.0 ||
        fabs(p[P_A] + p[P_B] - p[P_L]) > 1.0e-6 * fmax(p[P_L], 1.0)) return 0;
    if (p[P_RHO_AIR] < 0.0 || p[P_CDA] < 0.0 || p[P_CRR] < 0.0) return 0;
    if (p[P_CF] <= 0.0 || p[P_CR] <= 0.0) return 0;
    if (p[P_IF] <= 0.0 || p[P_IR] <= 0.0) return 0;
    if (p[P_ETA_GEAR] <= 0.0 || p[P_ETA_GEAR] > 1.0) return 0;
    if (p[P_TPK_F] <= 0.0 || p[P_TREGEN_F] <= 0.0 || p[P_PPK_F] <= 0.0 ||
        p[P_WMAX_F] <= 0.0 || p[P_TPK_R] <= 0.0 || p[P_TREGEN_R] <= 0.0 ||
        p[P_PPK_R] <= 0.0 || p[P_WMAX_R] <= 0.0 ||
        p[P_PDIS_MAX] < 0.0 || p[P_PCHG_MAX] < 0.0) return 0;
    if (p[P_ETA_MOT_F] <= 0.0 || p[P_ETA_MOT_F] > 1.0 ||
        p[P_ETA_REG_F] <= 0.0 || p[P_ETA_REG_F] > 1.0 ||
        p[P_ETA_MOT_R] <= 0.0 || p[P_ETA_MOT_R] > 1.0 ||
        p[P_ETA_REG_R] <= 0.0 || p[P_ETA_REG_R] > 1.0) return 0;
    if (p[P_OCV0] <= 0.0 || p[P_OCV50] <= p[P_OCV0] || p[P_OCV100] <= p[P_OCV50]) return 0;
    if (p[P_Q_AH] <= 0.0 || p[P_R25] <= 0.0 || p[P_R_TEMP_COEFF] < 0.0 ||
        p[P_IDIS_MAX] <= 0.0 || p[P_ICHG_MAX] <= 0.0 || p[P_CTH] <= 0.0 ||
        p[P_UA] < 0.0 || p[P_PAUX] < 0.0 || p[P_V_NOM] <= 0.0) return 0;
    if (p[P_SOC_MIN] < 0.0 || p[P_SOC_MAX] > 1.0 || p[P_SOC_MIN] >= p[P_SOC_MAX]) return 0;
    if (p[P_T_DERATE] >= p[P_T_SAFE]) return 0;
    if (p[P_VX_MIN] <= 0.0 || p[P_STEER_MAX] <= 0.0 || p[P_STEER_MAX] >= EVG_PI/2.0 ||
        p[P_MU_MIN] <= 0.0 || p[P_MU_MAX] < p[P_MU_MIN] ||
        p[P_GRADE_MAX] < 0.0 || p[P_GRADE_MAX] >= EVG_PI/2.0 ||
        p[P_T_MIN] <= -273.15 || p[P_T_MIN] >= p[P_T_MAX] ||
        p[P_VX_MAX] <= p[P_VX_MIN] || p[P_VY_ABS_MAX] <= 0.0 ||
        p[P_YAW_ABS_MAX] <= 0.0 || p[P_TAMB] < p[P_T_MIN] || p[P_TAMB] > p[P_T_MAX] ||
        p[P_T_DERATE] < p[P_T_MIN] || p[P_T_SAFE] > p[P_T_MAX] ||
        p[P_R25] * (1.0 + p[P_R_TEMP_COEFF] * (fmin(p[P_T_MIN],25.0)-25.0)) <= 0.0) return 0;
    return 1;
}

int evg_plant_validate_state(const double x[EVG_PLANT_STATE_COUNT],
                             const double p[EVG_PLANT_PARAMETER_COUNT])
{
    if (!finite_array(x, EVG_PLANT_STATE_COUNT) ||
        !finite_array(p, EVG_PLANT_PARAMETER_COUNT)) return 0;
    if (x[EVG_X_VX] < p[P_VX_MIN] || x[EVG_X_VX] > p[P_VX_MAX]) return 0;
    if (fabs(x[EVG_X_VY]) > p[P_VY_ABS_MAX] || fabs(x[EVG_X_YAW_RATE]) > p[P_YAW_ABS_MAX]) return 0;
    if (x[EVG_X_SOC] < p[P_SOC_MIN] || x[EVG_X_SOC] > p[P_SOC_MAX]) return 0;
    if (x[EVG_X_BATTERY_TEMP] < p[P_T_MIN] || x[EVG_X_BATTERY_TEMP] > p[P_T_MAX]) return 0;
    return 1;
}

int evg_plant_init(evg_plant_t *plant,
                   const double p[EVG_PLANT_PARAMETER_COUNT],
                   const double initial_state[EVG_PLANT_STATE_COUNT])
{
    if (plant == NULL || p == NULL || initial_state == NULL) return EVG_PLANT_BAD_ARGUMENT;
    memset(plant, 0, sizeof(*plant));
    if (!evg_plant_validate_parameters(p)) return EVG_PLANT_INVALID_PARAMETERS;
    if (!evg_plant_validate_state(initial_state, p)) return EVG_PLANT_INVALID_STATE;
    memcpy(plant->parameter, p, sizeof(plant->parameter));
    memcpy(plant->state, initial_state, sizeof(plant->state));
    plant->tick_index = 0u;
    plant->initialized = 1u;
    return EVG_PLANT_OK;
}

int evg_plant_init_default(evg_plant_t *plant)
{
    double p[EVG_PLANT_PARAMETER_COUNT];
    double x0[EVG_PLANT_STATE_COUNT];
    evg_plant_default_parameters(p);
    evg_plant_default_initial_state(x0);
    return evg_plant_init(plant, p, x0);
}

/* Exact scalar translation of evg_plant_rhs_v04.m. */
static void evg_rhs(const double x[8], const double u[5], const double p[56],
                    double dx[8], double d[32])
{
    const double m=p[P_M], Iz=p[P_IZ], a=p[P_A], b=p[P_B], L=p[P_L];
    const double Rw=p[P_RW], g=p[P_G], rhoAir=p[P_RHO_AIR], CdA=p[P_CDA];
    const double Crr=p[P_CRR], Cf=p[P_CF], Cr=p[P_CR];
    const double iF=p[P_IF], iR=p[P_IR], etaGear=p[P_ETA_GEAR];
    const double TpkF=p[P_TPK_F], TregenF=p[P_TREGEN_F], PpkF=p[P_PPK_F], wmaxF=p[P_WMAX_F];
    const double etaMotF=p[P_ETA_MOT_F], etaRegF=p[P_ETA_REG_F];
    const double TpkR=p[P_TPK_R], TregenR=p[P_TREGEN_R], PpkR=p[P_PPK_R], wmaxR=p[P_WMAX_R];
    const double etaMotR=p[P_ETA_MOT_R], etaRegR=p[P_ETA_REG_R];
    const double OCV0=p[P_OCV0], OCV50=p[P_OCV50], OCV100=p[P_OCV100];
    const double Q_Ah=p[P_Q_AH], R25=p[P_R25], resistanceTempCoeff=p[P_R_TEMP_COEFF];
    const double IdisMax=p[P_IDIS_MAX], IchgMax=p[P_ICHG_MAX];
    const double PdisMax=p[P_PDIS_MAX], PchgMax=p[P_PCHG_MAX];
    const double Cth=p[P_CTH], UA=p[P_UA], Tamb=p[P_TAMB], Paux=p[P_PAUX];
    const double SOCmin=p[P_SOC_MIN], SOCmax=p[P_SOC_MAX];
    const double Tderate=p[P_T_DERATE], Tsafe=p[P_T_SAFE];
    const double maxSteer=p[P_STEER_MAX], muMin=p[P_MU_MIN], muMax=p[P_MU_MAX];
    const double maxGrade=p[P_GRADE_MAX];
    const double vx=x[0], vy=x[1], r=x[2], psi=x[5], soc=x[6], Tpack=x[7];
    const double TcmdF=u[0], TcmdR=u[1], delta=u[2], mu=u[3], grade=u[4];
    double alphaF, slipAngleR, FzF, FzR, capF, capR;
    double omegaF, omegaR, TposF, TposR, TactualF, TactualR;
    double FyFlinear, FyRlinear, FyF, FyR, FxFmax, FxRmax, FxFraw, FxRraw, FxF, FxR;
    double OCV, R0, thermalScale, socDisScale, socChgScale;
    double PdisByCurrent, PchgByCurrent, PdisAvailable, PchgAvailable;
    double PmechF, PmechR, PdcF, PdcR, PbatteryDemandBeforeBatteryLimit;
    double batteryLimitFlag=0.0, motoringDc, regenCredit, availableMotoringDc, scaleMotoring;
    double regenDcMagnitude, motoringCredit, allowedRegenDc, scaleRegen;
    double FyFmax, FyRmax, PbatteryDemandAfterTorqueLimit, Pbattery, unservedAuxPower;
    double disc, den, Ibattery, Vterminal, dSOC, dTpack;
    double FxFbody, FyFbody, Fdrag, Frolling, Fgrade, ax, ay, yawAccel, dX, dY, dPsi;
    double motorLimitF, motorLimitR, rhoF, rhoR;

    memset(dx, 0, 8u*sizeof(double));
    memset(d, 0, 32u*sizeof(double));

    if (fabs(delta)>maxSteer || mu<muMin || mu>muMax || fabs(grade)>maxGrade) {
        d[30]=1.0;
        return;
    }

    alphaF = delta - atan2(vy + a*r, vx);
    slipAngleR = -atan2(vy - b*r, vx);
    FzF = m*g*b/L;
    FzR = m*g*a/L;
    capF = mu*FzF;
    capR = mu*FzR;

    omegaF = vx/Rw*iF;
    omegaR = vx/Rw*iR;
    TposF = fmin(TpkF, PpkF/fmax(fabs(omegaF),1.0));
    TposR = fmin(TpkR, PpkR/fmax(fabs(omegaR),1.0));
    TactualF = clampd(TcmdF,-TregenF,TposF);
    TactualR = clampd(TcmdR,-TregenR,TposR);
    if (fabs(omegaF)>wmaxF) TactualF=0.0;
    if (fabs(omegaR)>wmaxR) TactualR=0.0;

    FyFlinear=Cf*alphaF;
    FyRlinear=Cr*slipAngleR;
    FyF=clampd(FyFlinear,-capF,capF);
    FyR=clampd(FyRlinear,-capR,capR);
    FxFmax=sqrt(fmax(capF*capF-FyF*FyF,0.0));
    FxRmax=sqrt(fmax(capR*capR-FyR*FyR,0.0));

    FxFraw=(TactualF>=0.0)?(TactualF*iF*etaGear/Rw):(TactualF*iF/(etaGear*Rw));
    FxRraw=(TactualR>=0.0)?(TactualR*iR*etaGear/Rw):(TactualR*iR/(etaGear*Rw));
    FxF=clampd(FxFraw,-FxFmax,FxFmax);
    FxR=clampd(FxRraw,-FxRmax,FxRmax);
    TactualF=(FxF>=0.0)?(FxF*Rw/(iF*etaGear)):(FxF*Rw*etaGear/iF);
    TactualR=(FxR>=0.0)?(FxR*Rw/(iR*etaGear)):(FxR*Rw*etaGear/iR);

    OCV=(soc<=0.5)?(OCV0+(OCV50-OCV0)*(soc/0.5)):
        (OCV50+(OCV100-OCV50)*((soc-0.5)/0.5));
    R0=R25*(1.0+resistanceTempCoeff*(Tpack-25.0));

    thermalScale=1.0;
    if (Tpack>=Tsafe) thermalScale=0.0;
    else if (Tpack>Tderate) thermalScale=(Tsafe-Tpack)/(Tsafe-Tderate);
    socDisScale=1.0;
    if (soc<=SOCmin) socDisScale=0.0;
    else if (soc<0.15) socDisScale=(soc-SOCmin)/(0.15-SOCmin);
    socChgScale=1.0;
    if (soc>=SOCmax) socChgScale=0.0;
    else if (soc>0.90) socChgScale=(SOCmax-soc)/(SOCmax-0.90);

    PdisByCurrent=IdisMax*(OCV-IdisMax*R0);
    PchgByCurrent=IchgMax*(OCV+IchgMax*R0);
    PdisAvailable=fmin(PdisMax,fmax(PdisByCurrent,0.0))*thermalScale*socDisScale;
    PchgAvailable=fmin(PchgMax,fmax(PchgByCurrent,0.0))*thermalScale*socChgScale;

    PmechF=TactualF*omegaF;
    PmechR=TactualR*omegaR;
    PdcF=(PmechF>=0.0)?(PmechF/etaMotF):(PmechF*etaRegF);
    PdcR=(PmechR>=0.0)?(PmechR/etaMotR):(PmechR*etaRegR);
    PbatteryDemandBeforeBatteryLimit=PdcF+PdcR+Paux;

    if (PbatteryDemandBeforeBatteryLimit>PdisAvailable) {
        motoringDc=fmax(PdcF,0.0)+fmax(PdcR,0.0);
        regenCredit=fmax(-PdcF,0.0)+fmax(-PdcR,0.0);
        availableMotoringDc=fmax(PdisAvailable-Paux+regenCredit,0.0);
        if (motoringDc>1.0e-12) {
            scaleMotoring=clampd(availableMotoringDc/motoringDc,0.0,1.0);
            if (PdcF>0.0) TactualF*=scaleMotoring;
            if (PdcR>0.0) TactualR*=scaleMotoring;
        }
        batteryLimitFlag=1.0;
    } else if (PbatteryDemandBeforeBatteryLimit < -PchgAvailable) {
        regenDcMagnitude=fmax(-PdcF,0.0)+fmax(-PdcR,0.0);
        motoringCredit=fmax(PdcF,0.0)+fmax(PdcR,0.0);
        allowedRegenDc=PchgAvailable+Paux+motoringCredit;
        if (regenDcMagnitude>1.0e-12) {
            scaleRegen=clampd(allowedRegenDc/regenDcMagnitude,0.0,1.0);
            if (PdcF<0.0) TactualF*=scaleRegen;
            if (PdcR<0.0) TactualR*=scaleRegen;
        }
        batteryLimitFlag=1.0;
    }

    FxFraw=(TactualF>=0.0)?(TactualF*iF*etaGear/Rw):(TactualF*iF/(etaGear*Rw));
    FxRraw=(TactualR>=0.0)?(TactualR*iR*etaGear/Rw):(TactualR*iR/(etaGear*Rw));
    FxF=clampd(FxFraw,-FxFmax,FxFmax);
    FxR=clampd(FxRraw,-FxRmax,FxRmax);
    FyFmax=sqrt(fmax(capF*capF-FxF*FxF,0.0));
    FyRmax=sqrt(fmax(capR*capR-FxR*FxR,0.0));
    FyF=clampd(FyFlinear,-FyFmax,FyFmax);
    FyR=clampd(FyRlinear,-FyRmax,FyRmax);

    PmechF=TactualF*omegaF;
    PmechR=TactualR*omegaR;
    PdcF=(PmechF>=0.0)?(PmechF/etaMotF):(PmechF*etaRegF);
    PdcR=(PmechR>=0.0)?(PmechR/etaMotR):(PmechR*etaRegR);
    PbatteryDemandAfterTorqueLimit=PdcF+PdcR+Paux;
    Pbattery=clampd(PbatteryDemandAfterTorqueLimit,-PchgAvailable,PdisAvailable);
    unservedAuxPower=fmax(PbatteryDemandAfterTorqueLimit-PdisAvailable,0.0);
    if (fabs(Pbattery-PbatteryDemandAfterTorqueLimit)>1.0e-6 || unservedAuxPower>1.0e-6)
        batteryLimitFlag=1.0;

    disc=fmax(OCV*OCV-4.0*R0*Pbattery,0.0);
    den=OCV+sqrt(disc);
    Ibattery=(den>1.0e-12)?(2.0*Pbattery/den):0.0;
    Vterminal=OCV-Ibattery*R0;
    dSOC=-Ibattery/(3600.0*Q_Ah);
    if (soc<=SOCmin && dSOC<0.0) dSOC=0.0;
    else if (soc>=SOCmax && dSOC>0.0) dSOC=0.0;
    dTpack=(Ibattery*Ibattery*R0-UA*(Tpack-Tamb))/Cth;

    FxFbody=FxF*cos(delta)-FyF*sin(delta);
    FyFbody=FxF*sin(delta)+FyF*cos(delta);
    Fdrag=0.5*rhoAir*CdA*vx*fabs(vx);
    Frolling=Crr*m*g*tanh(vx/0.5);
    Fgrade=m*g*sin(grade);
    ax=(FxFbody+FxR-Fdrag-Frolling-Fgrade)/m+r*vy;
    ay=(FyFbody+FyR)/m-r*vx;
    yawAccel=(a*FyFbody-b*FyR)/Iz;
    dX=vx*cos(psi)-vy*sin(psi);
    dY=vx*sin(psi)+vy*cos(psi);
    dPsi=r;

    dx[0]=ax; dx[1]=ay; dx[2]=yawAccel;
    dx[3]=dX; dx[4]=dY; dx[5]=dPsi; dx[6]=dSOC; dx[7]=dTpack;

    motorLimitF=(fabs(TactualF-TcmdF)>1.0e-9)?1.0:0.0;
    motorLimitR=(fabs(TactualR-TcmdR)>1.0e-9)?1.0:0.0;
    rhoF=sqrt(FxF*FxF+FyF*FyF)/fmax(capF,1.0e-9);
    rhoR=sqrt(FxR*FxR+FyR*FyR)/fmax(capR,1.0e-9);
    d[0]=ax; d[1]=ay; d[2]=yawAccel; d[3]=FxF; d[4]=FxR;
    d[5]=FyFbody; d[6]=FyR; d[7]=FzF; d[8]=FzR;
    d[9]=rhoF; d[10]=rhoR; d[11]=omegaF; d[12]=omegaR;
    d[13]=TactualF; d[14]=TactualR; d[15]=PmechF; d[16]=PmechR;
    d[17]=PdcF; d[18]=PdcR; d[19]=PbatteryDemandBeforeBatteryLimit;
    d[20]=Pbattery; d[21]=OCV; d[22]=R0; d[23]=Ibattery; d[24]=Vterminal;
    d[25]=batteryLimitFlag; d[26]=motorLimitF; d[27]=motorLimitR;
    d[28]=dSOC; d[29]=dTpack; d[30]=0.0; d[31]=unservedAuxPower;
}

int evg_plant_evaluate(const double state[EVG_PLANT_STATE_COUNT],
                       const evg_plant_input_t *input,
                       const double parameters[EVG_PLANT_PARAMETER_COUNT],
                       double derivative[EVG_PLANT_STATE_COUNT],
                       double diagnostic[EVG_PLANT_DIAGNOSTIC_COUNT])
{
    double u[5];
    if (state == NULL || input == NULL || parameters == NULL ||
        derivative == NULL || diagnostic == NULL) return EVG_PLANT_BAD_ARGUMENT;
    memset(derivative, 0, EVG_PLANT_STATE_COUNT * sizeof(double));
    memset(diagnostic, 0, EVG_PLANT_DIAGNOSTIC_COUNT * sizeof(double));
    if (!evg_plant_validate_parameters(parameters)) {
        diagnostic[EVG_D_INVALID_DOMAIN] = 1.0;
        return EVG_PLANT_INVALID_PARAMETERS;
    }
    u[0]=input->front_motor_torque_request_nm;
    u[1]=input->rear_motor_torque_request_nm;
    u[2]=input->steering_angle_rad;
    u[3]=input->road_friction_coefficient;
    u[4]=input->road_grade_rad;
    if (!finite_array(u,5u) || fabs(u[2])>parameters[P_STEER_MAX] ||
        u[3]<parameters[P_MU_MIN] || u[3]>parameters[P_MU_MAX] ||
        fabs(u[4])>parameters[P_GRADE_MAX]) {
        diagnostic[EVG_D_INVALID_DOMAIN] = 1.0;
        return EVG_PLANT_INVALID_INPUT;
    }
    if (!evg_plant_validate_state(state,parameters)) {
        diagnostic[EVG_D_INVALID_DOMAIN] = 1.0;
        return EVG_PLANT_INVALID_STATE;
    }
    evg_rhs(state,u,parameters,derivative,diagnostic);
    if (diagnostic[EVG_D_INVALID_DOMAIN] != 0.0) return EVG_PLANT_INVALID_INPUT;
    if (!finite_array(derivative,EVG_PLANT_STATE_COUNT) ||
        !finite_array(diagnostic,EVG_PLANT_DIAGNOSTIC_COUNT)) {
        memset(derivative,0,EVG_PLANT_STATE_COUNT*sizeof(double));
        memset(diagnostic,0,EVG_PLANT_DIAGNOSTIC_COUNT*sizeof(double));
        diagnostic[EVG_D_INVALID_DOMAIN]=1.0;
        return EVG_PLANT_NUMERIC_ERROR;
    }
    return EVG_PLANT_OK;
}

int evg_plant_step(evg_plant_t *plant,
                   const evg_plant_input_t *input,
                   evg_plant_output_t *output)
{
    double u[5], dx[8], d[32], next_state[8];
    size_t i;
    int status = EVG_PLANT_OK;
    if (plant == NULL || input == NULL || output == NULL) return EVG_PLANT_BAD_ARGUMENT;
    memset(output, 0, sizeof(*output));
    if (plant->initialized != 1u) {
        output->status = EVG_PLANT_NOT_INITIALIZED;
        return EVG_PLANT_NOT_INITIALIZED;
    }
    u[0]=input->front_motor_torque_request_nm;
    u[1]=input->rear_motor_torque_request_nm;
    u[2]=input->steering_angle_rad;
    u[3]=input->road_friction_coefficient;
    u[4]=input->road_grade_rad;
    memcpy(output->state, plant->state, sizeof(output->state));
    output->tick_index=plant->tick_index;

    if (!evg_plant_validate_parameters(plant->parameter)) {
        output->diagnostic[EVG_D_INVALID_DOMAIN]=1.0;
        output->status=EVG_PLANT_INVALID_PARAMETERS;
        return EVG_PLANT_INVALID_PARAMETERS;
    }
    if (!finite_array(u,5u) || fabs(u[2])>plant->parameter[P_STEER_MAX] ||
        u[3]<plant->parameter[P_MU_MIN] || u[3]>plant->parameter[P_MU_MAX] ||
        fabs(u[4])>plant->parameter[P_GRADE_MAX]) {
        output->diagnostic[EVG_D_INVALID_DOMAIN]=1.0;
        output->status=EVG_PLANT_INVALID_INPUT;
        return EVG_PLANT_INVALID_INPUT;
    }
    if (!evg_plant_validate_state(plant->state,plant->parameter)) {
        output->diagnostic[EVG_D_INVALID_DOMAIN]=1.0;
        output->status=EVG_PLANT_INVALID_STATE;
        return EVG_PLANT_INVALID_STATE;
    }

    evg_rhs(plant->state,u,plant->parameter,dx,d);
    if (d[EVG_D_INVALID_DOMAIN] != 0.0) {
        memcpy(output->diagnostic,d,sizeof(d));
        output->status=EVG_PLANT_INVALID_INPUT;
        return EVG_PLANT_INVALID_INPUT;
    }
    for (i=0;i<8u;++i) {
        next_state[i]=plant->state[i]+EVG_PLANT_SAMPLE_TIME_S*dx[i];
    }
    if (!finite_array(next_state,8u) || !finite_array(d,32u)) {
        output->diagnostic[EVG_D_INVALID_DOMAIN]=1.0;
        output->status=EVG_PLANT_NUMERIC_ERROR;
        return EVG_PLANT_NUMERIC_ERROR;
    }
    memcpy(output->diagnostic,d,sizeof(d));
    if (!evg_plant_validate_state(next_state,plant->parameter)) {
        output->diagnostic[EVG_D_INVALID_DOMAIN]=1.0;
        output->status=EVG_PLANT_DOMAIN_EXIT;
        return EVG_PLANT_DOMAIN_EXIT;
    }
    memcpy(plant->state,next_state,sizeof(next_state));
    plant->tick_index++;
    output->status=(uint32_t)status;
    return status;
}

int evg_plant_get_state(const evg_plant_t *plant,
                        double state_out[EVG_PLANT_STATE_COUNT])
{
    if (plant == NULL || state_out == NULL) return EVG_PLANT_BAD_ARGUMENT;
    if (plant->initialized != 1u) return EVG_PLANT_NOT_INITIALIZED;
    memcpy(state_out,plant->state,sizeof(plant->state));
    return EVG_PLANT_OK;
}
