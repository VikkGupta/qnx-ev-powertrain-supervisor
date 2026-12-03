function [dx, diag] = evg_plant_rhs_v04(x, u, p)
%EVG_PLANT_RHS_V04 Code-generation-compatible 3-DOF EV bicycle plant equations.
%
% State x (8x1): [vx; vy; yawRate; X; Y; heading; SOC; batteryTemperature]
% Input u (5x1): [frontMotorTorque; rearMotorTorque; steer; roadMu; grade]
% Parameter p: 56-element vector from evg_hv_parameters_v04().
%
% Sign convention: positive motor torque propels; negative torque regenerates.
% Battery current and terminal power are positive during discharge.
%
% v0.4 contract:
% - The model is valid inside explicit forward-speed, lateral/yaw and battery-temperature domains; standstill/reverse are excluded.
% - Out-of-domain state/environment inputs are rejected (diag(31)=1), not
%   silently clamped. Motor torque requests remain saturating actuator inputs.
% - The current RHS also repeats parameter validation on each call for defensive standalone use.
%   Profile this cost on QNX; optimize only through a separately tested change.
% - The QNX guardian must independently validate and constrain commands.
%
% The model is illustrative and not OEM-calibrated or safety-qualified.

%#codegen

dx = zeros(8,1);
diag = zeros(32,1);

% Shape and finite-value guard. Parameter-domain validation is repeated here
% for robust standalone use; the application must also validate at startup.
if numel(x) ~= 8 || numel(u) ~= 5 || numel(p) ~= 56 || ...
        any(~isfinite(u)) || any(~isfinite(x)) || any(~isfinite(p))
    diag(31) = 1.0;
    return;
end
[paramValid, ~] = evg_validate_parameters_v04(p);
[stateValid, ~] = evg_validate_state_v04(x,p);
if ~paramValid || ~stateValid
    diag(31) = 1.0;
    return;
end

% Parameter unpacking.
m       = p(1);
Iz      = p(2);
a       = p(3);
b       = p(4);
L       = p(5);
Rw      = p(6);
g       = p(7);
rhoAir  = p(8);
CdA     = p(9);
Crr     = p(10);
Cf      = p(11);
Cr      = p(12);
iF      = p(13);
iR      = p(14);
etaGear = p(15);
TpkF    = p(16);
TregenF = p(17);
PpkF    = p(18);
wmaxF   = p(19);
etaMotF = p(20);
etaRegF = p(21);
TpkR    = p(22);
TregenR = p(23);
PpkR    = p(24);
wmaxR   = p(25);
etaMotR = p(26);
etaRegR = p(27);
OCV0    = p(28);
OCV50   = p(29);
OCV100  = p(30);
Q_Ah    = p(31);
R25     = p(32);
resistanceTempCoeff = p(33);
IdisMax = p(34);
IchgMax = p(35);
PdisMax = p(36);
PchgMax = p(37);
Cth     = p(38);
UA      = p(39);
Tamb    = p(40);
Paux    = p(41);
SOCmin  = p(42);
SOCmax  = p(43);
Tderate = p(44);
Tsafe   = p(45);
% p(46): nominal pack voltage retained for traceability.
maxSteer = p(48);
muMin   = p(49);
muMax   = p(50);
maxGrade = p(51);

% State validity is handled by evg_validate_state; environment inputs are checked below.
vx = x(1);
vy = x(2);
r  = x(3);
psi = x(6);
soc = x(7);
Tpack = x(8);
TcmdF = u(1);
TcmdR = u(2);
delta = u(3);
mu = u(4);
grade = u(5);

if abs(delta) > maxSteer || mu < muMin || mu > muMax || ...
        abs(grade) > maxGrade
    diag(31) = 1.0;
    return;
end

% Forward-operation slip angles. vx is validated above; no abs(vx) masking.
alphaF = delta - atan2(vy + a*r,vx);
slipAngleR = -atan2(vy - b*r,vx);

% Static axle normal loads; longitudinal/lateral load transfer is omitted.
FzF = m*g*b/L;
FzR = m*g*a/L;
capF = mu*FzF;
capR = mu*FzR;

% Motor speed and local motor torque/power/speed envelopes.
omegaF = vx/Rw*iF;
omegaR = vx/Rw*iR;
TposF = min(TpkF,PpkF/max(abs(omegaF),1.0));
TposR = min(TpkR,PpkR/max(abs(omegaR),1.0));
TactualF = min(max(TcmdF,-TregenF),TposF);
TactualR = min(max(TcmdR,-TregenR),TposR);
if abs(omegaF) > wmaxF
    TactualF = 0.0;
end
if abs(omegaR) > wmaxR
    TactualR = 0.0;
end

% Lateral-force-first combined-slip policy.
FyFlinear = Cf*alphaF;
FyRlinear = Cr*slipAngleR;
FyF = min(max(FyFlinear,-capF),capF);
FyR = min(max(FyRlinear,-capR),capR);
FxFmax = sqrt(max(capF*capF-FyF*FyF,0.0));
FxRmax = sqrt(max(capR*capR-FyR*FyR,0.0));

% Direction-dependent gearbox torque transfer.
if TactualF >= 0.0
    FxFraw = TactualF*iF*etaGear/Rw;
else
    FxFraw = TactualF*iF/(etaGear*Rw);
end
if TactualR >= 0.0
    FxRraw = TactualR*iR*etaGear/Rw;
else
    FxRraw = TactualR*iR/(etaGear*Rw);
end
FxF = min(max(FxFraw,-FxFmax),FxFmax);
FxR = min(max(FxRraw,-FxRmax),FxRmax);

% Back-calculate equivalent motor torque from tyre-limited axle force.
if FxF >= 0.0
    TactualF = FxF*Rw/(iF*etaGear);
else
    TactualF = FxF*Rw*etaGear/iF;
end
if FxR >= 0.0
    TactualR = FxR*Rw/(iR*etaGear);
else
    TactualR = FxR*Rw*etaGear/iR;
end

% Battery OCV and temperature-dependent series resistance.
if soc <= 0.5
    OCV = OCV0+(OCV50-OCV0)*(soc/0.5);
else
    OCV = OCV50+(OCV100-OCV50)*((soc-0.5)/0.5);
end
R0 = R25*(1.0+resistanceTempCoeff*(Tpack-25.0));

% Thermal and SOC derating of battery power acceptance.
thermalScale = 1.0;
if Tpack >= Tsafe
    thermalScale = 0.0;
elseif Tpack > Tderate
    thermalScale = (Tsafe-Tpack)/(Tsafe-Tderate);
end
socDisScale = 1.0;
if soc <= SOCmin
    socDisScale = 0.0;
elseif soc < 0.15
    socDisScale = (soc-SOCmin)/(0.15-SOCmin);
end
socChgScale = 1.0;
if soc >= SOCmax
    socChgScale = 0.0;
elseif soc > 0.90
    socChgScale = (SOCmax-soc)/(SOCmax-0.90);
end

% Terminal-power acceptance derived from current and nameplate power limits.
PdisByCurrent = IdisMax*(OCV-IdisMax*R0);
PchgByCurrent = IchgMax*(OCV+IchgMax*R0);
PdisAvailable = min(PdisMax,max(PdisByCurrent,0.0))*thermalScale*socDisScale;
PchgAvailable = min(PchgMax,max(PchgByCurrent,0.0))*thermalScale*socChgScale;

% Initial motor DC power after motor and tyre limits.
PmechF = TactualF*omegaF;
PmechR = TactualR*omegaR;
if PmechF >= 0.0
    PdcF = PmechF/etaMotF;
else
    PdcF = PmechF*etaRegF;
end
if PmechR >= 0.0
    PdcR = PmechR/etaMotR;
else
    PdcR = PmechR*etaRegR;
end
PbatteryDemandBeforeBatteryLimit = PdcF+PdcR+Paux;

% Battery power acceptance feeds back into the corresponding torque direction.
batteryLimitFlag = 0.0;
if PbatteryDemandBeforeBatteryLimit > PdisAvailable
    motoringDc = max(PdcF,0.0)+max(PdcR,0.0);
    regenCredit = max(-PdcF,0.0)+max(-PdcR,0.0);
    availableMotoringDc = max(PdisAvailable-Paux+regenCredit,0.0);
    if motoringDc > 1.0e-12
        scaleMotoring = min(max(availableMotoringDc/motoringDc,0.0),1.0);
        if PdcF > 0.0
            TactualF = TactualF*scaleMotoring;
        end
        if PdcR > 0.0
            TactualR = TactualR*scaleMotoring;
        end
    end
    batteryLimitFlag = 1.0;
elseif PbatteryDemandBeforeBatteryLimit < -PchgAvailable
    regenDcMagnitude = max(-PdcF,0.0)+max(-PdcR,0.0);
    motoringCredit = max(PdcF,0.0)+max(PdcR,0.0);
    allowedRegenDc = PchgAvailable+Paux+motoringCredit;
    if regenDcMagnitude > 1.0e-12
        scaleRegen = min(max(allowedRegenDc/regenDcMagnitude,0.0),1.0);
        if PdcF < 0.0
            TactualF = TactualF*scaleRegen;
        end
        if PdcR < 0.0
            TactualR = TactualR*scaleRegen;
        end
    end
    batteryLimitFlag = 1.0;
end

% Recalculate final longitudinal force from battery-limited torque.
if TactualF >= 0.0
    FxFraw = TactualF*iF*etaGear/Rw;
else
    FxFraw = TactualF*iF/(etaGear*Rw);
end
if TactualR >= 0.0
    FxRraw = TactualR*iR*etaGear/Rw;
else
    FxRraw = TactualR*iR/(etaGear*Rw);
end
FxF = min(max(FxFraw,-FxFmax),FxFmax);
FxR = min(max(FxRraw,-FxRmax),FxRmax);
FyFmax = sqrt(max(capF*capF-FxF*FxF,0.0));
FyRmax = sqrt(max(capR*capR-FxR*FxR,0.0));
FyF = min(max(FyFlinear,-FyFmax),FyFmax);
FyR = min(max(FyRlinear,-FyRmax),FyRmax);

% Final electrical power at the torque actually transmitted to the axles.
PmechF = TactualF*omegaF;
PmechR = TactualR*omegaR;
if PmechF >= 0.0
    PdcF = PmechF/etaMotF;
else
    PdcF = PmechF*etaRegF;
end
if PmechR >= 0.0
    PdcR = PmechR/etaMotR;
else
    PdcR = PmechR*etaRegR;
end
PbatteryDemandAfterTorqueLimit = PdcF+PdcR+Paux;

% Auxiliary load shedding is explicit if the battery cannot supply even Paux.
Pbattery = min(max(PbatteryDemandAfterTorqueLimit,-PchgAvailable),PdisAvailable);
unservedAuxPower = max(PbatteryDemandAfterTorqueLimit-PdisAvailable,0.0);
if abs(Pbattery-PbatteryDemandAfterTorqueLimit) > 1.0e-6 || unservedAuxPower > 1.0e-6
    batteryLimitFlag = 1.0;
end

% Stable low-current root of P = (OCV - I*R0)*I.
disc = max(OCV*OCV-4.0*R0*Pbattery,0.0);
den = OCV+sqrt(disc);
if den > 1.0e-12
    Ibattery = 2.0*Pbattery/den;
else
    Ibattery = 0.0;
end
Vterminal = OCV-Ibattery*R0;

dSOC = -Ibattery/(3600.0*Q_Ah);
if soc <= SOCmin && dSOC < 0.0
    dSOC = 0.0;
elseif soc >= SOCmax && dSOC > 0.0
    dSOC = 0.0;
end
dTpack = (Ibattery*Ibattery*R0-UA*(Tpack-Tamb))/Cth;

% Rotate front axle forces into vehicle body axes.
FxFbody = FxF*cos(delta)-FyF*sin(delta);
FyFbody = FxF*sin(delta)+FyF*cos(delta);

% Road loads and 3-DOF body equations.
Fdrag = 0.5*rhoAir*CdA*vx*abs(vx);
Frolling = Crr*m*g*tanh(vx/0.5);
Fgrade = m*g*sin(grade);
ax = (FxFbody+FxR-Fdrag-Frolling-Fgrade)/m + r*vy;
ay = (FyFbody+FyR)/m - r*vx;
yawAccel = (a*FyFbody-b*FyR)/Iz;

% Planar position and heading kinematics.
dX = vx*cos(psi)-vy*sin(psi);
dY = vx*sin(psi)+vy*cos(psi);
dPsi = r;

dx(1) = ax;
dx(2) = ay;
dx(3) = yawAccel;
dx(4) = dX;
dx(5) = dY;
dx(6) = dPsi;
dx(7) = dSOC;
dx(8) = dTpack;

% Fixed 32-channel diagnostics contract.
motorLimitF = double(abs(TactualF-TcmdF) > 1.0e-9);
motorLimitR = double(abs(TactualR-TcmdR) > 1.0e-9);
rhoF = sqrt(FxF*FxF+FyF*FyF)/max(capF,1.0e-9);
rhoR = sqrt(FxR*FxR+FyR*FyR)/max(capR,1.0e-9);

diag(1) = ax;
diag(2) = ay;
diag(3) = yawAccel;
diag(4) = FxF;
diag(5) = FxR;
diag(6) = FyFbody;
diag(7) = FyR;
diag(8) = FzF;
diag(9) = FzR;
diag(10) = rhoF;
diag(11) = rhoR;
diag(12) = omegaF;
diag(13) = omegaR;
diag(14) = TactualF;
diag(15) = TactualR;
diag(16) = PmechF;
diag(17) = PmechR;
diag(18) = PdcF;
diag(19) = PdcR;
diag(20) = PbatteryDemandBeforeBatteryLimit;
diag(21) = Pbattery;
diag(22) = OCV;
diag(23) = R0;
diag(24) = Ibattery;
diag(25) = Vterminal;
diag(26) = batteryLimitFlag;
diag(27) = motorLimitF;
diag(28) = motorLimitR;
diag(29) = dSOC;
diag(30) = dTpack;
diag(31) = 0.0;
diag(32) = unservedAuxPower;
end
