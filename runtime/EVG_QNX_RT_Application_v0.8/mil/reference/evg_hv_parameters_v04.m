function P = evg_hv_parameters_v04()
%EVG_HV_PARAMETERS_V04 Parameters for the QNX EV Guardian 3-DOF review plant.
%
% Source basis: the project's Nominal_AWD_EV_14DOF_Parameters_v0.1.json.
% Many values are engineering assumptions, not OEM-calibrated data.
% See ../reference/high_voltage_baseline and ../docs/parameter_provenance.md.
%
% v0.4 adds explicit validity-domain parameters to the fixed vector.

P.modelName = 'EVG_3DOF_HV_Plant_v04';
P.Ts = 1.0e-3;
P.stopTime = 10.0;
P.modelVersion = '0.4.0';
P.interfaceVersion = uint32(1);

% Vehicle geometry and mass
P.mass_kg = 2000.0;
P.yawInertia_kgm2 = 3315.0;
P.a_cg_to_front_m = 1.46025;
P.b_cg_to_rear_m = 1.48975;
P.wheelbase_m = 2.95;
P.wheelRadius_m = 0.338;
P.gravity_mps2 = 9.81;

% Aerodynamics and rolling resistance
P.airDensity_kgpm3 = 1.225;
P.dragCoefficient = 0.23;
P.frontalArea_m2 = 2.35;
P.dragArea_m2 = P.dragCoefficient * P.frontalArea_m2;
P.rollingResistanceCoefficient = 0.012; % Provisional carry-forward assumption

% Axle-level bicycle tyre model; per-tyre stiffness is doubled to axle value.
P.corneringStiffnessPerTyre_Nprad = 70000.0;
P.corneringStiffnessFrontAxle_Nprad = 2.0 * P.corneringStiffnessPerTyre_Nprad;
P.corneringStiffnessRearAxle_Nprad = 2.0 * P.corneringStiffnessPerTyre_Nprad;
P.muDry = 0.95;
P.muWet = 0.65;
P.muSnow = 0.30;
P.muIce = 0.10;
P.forwardSpeedFloor_mps = 0.50; % Bicycle slip-angle model valid only at/above this speed
P.maxSteeringAngle_rad = 0.50;
P.minRoadFriction = 0.05;
P.maxRoadFriction = 1.50;
P.maxRoadGrade_rad = 0.15;
P.minPackTemperature_C = -40.0;
P.maxPackTemperature_C = 120.0;
P.maxForwardSpeed_mps = 80.0;
P.maxAbsLateralSpeed_mps = 40.0;
P.maxAbsYawRate_radps = 5.0;

% Dual e-axle model; torque values are motor-shaft quantities.
P.frontGearRatio = 9.0;
P.rearGearRatio = 9.0;
P.gearEfficiency = 0.97;
P.frontMotorPeakTorque_Nm = 200.0;
P.frontMotorRegenTorque_Nm = 160.0;
P.frontMotorPeakPower_W = 90000.0;
P.frontMotorMaxSpeed_rpm = 16000.0;
P.frontMotorMaxSpeed_radps = P.frontMotorMaxSpeed_rpm * 2.0*pi/60.0;
P.frontMotorEfficiency = 0.94;
P.frontRegenEfficiency = 0.90;
P.rearMotorPeakTorque_Nm = 280.0;
P.rearMotorRegenTorque_Nm = 220.0;
P.rearMotorPeakPower_W = 135000.0;
P.rearMotorMaxSpeed_rpm = 16000.0;
P.rearMotorMaxSpeed_radps = P.rearMotorMaxSpeed_rpm * 2.0*pi/60.0;
P.rearMotorEfficiency = 0.94;
P.rearRegenEfficiency = 0.90;

% HV battery equivalent model
P.packNominalVoltage_V = 700.0;
P.ocvAtSOC0_V = 620.0;
P.ocvAtSOC50_V = 713.0;
P.ocvAtSOC100_V = 806.0;
P.packCapacity_Ah = 120.0;
P.packResistanceAt25C_Ohm = 0.035;
P.resistanceTempCoefficient_perK = 0.006;
P.maxDischargeCurrent_A = 360.0;
P.maxChargeCurrent_A = 200.0;
P.maxDischargePower_W = 250000.0;
P.maxChargePower_W = 140000.0;
P.packThermalCapacity_JpK = 450000.0;
P.packCoolingUA_WpK = 100.0;
P.ambientTemperature_C = 25.0;
P.initialSOC = 0.80;
P.minSOC = 0.05;
P.maxSOC = 0.95;
P.thermalDerateStart_C = 50.0;
P.thermalSafe_C = 60.0;
P.auxiliaryPower_W = 1500.0;

% State x = [vx; vy; yawRate; X; Y; heading; SOC; Tpack]
P.initialState = [15.0; 0.0; 0.0; 0.0; 0.0; 0.0; P.initialSOC; 25.0];

% Fixed parameter vector consumed by evg_plant_rhs. Append-only in v0.4.
P.codegenVector = [ ...
    P.mass_kg, ...                              %  1
    P.yawInertia_kgm2, ...                      %  2
    P.a_cg_to_front_m, ...                      %  3
    P.b_cg_to_rear_m, ...                       %  4
    P.wheelbase_m, ...                          %  5
    P.wheelRadius_m, ...                        %  6
    P.gravity_mps2, ...                         %  7
    P.airDensity_kgpm3, ...                     %  8
    P.dragArea_m2, ...                          %  9
    P.rollingResistanceCoefficient, ...         % 10
    P.corneringStiffnessFrontAxle_Nprad, ...    % 11
    P.corneringStiffnessRearAxle_Nprad, ...     % 12
    P.frontGearRatio, ...                       % 13
    P.rearGearRatio, ...                        % 14
    P.gearEfficiency, ...                       % 15
    P.frontMotorPeakTorque_Nm, ...              % 16
    P.frontMotorRegenTorque_Nm, ...             % 17
    P.frontMotorPeakPower_W, ...                % 18
    P.frontMotorMaxSpeed_radps, ...             % 19
    P.frontMotorEfficiency, ...                 % 20
    P.frontRegenEfficiency, ...                 % 21
    P.rearMotorPeakTorque_Nm, ...               % 22
    P.rearMotorRegenTorque_Nm, ...              % 23
    P.rearMotorPeakPower_W, ...                 % 24
    P.rearMotorMaxSpeed_radps, ...              % 25
    P.rearMotorEfficiency, ...                  % 26
    P.rearRegenEfficiency, ...                  % 27
    P.ocvAtSOC0_V, ...                          % 28
    P.ocvAtSOC50_V, ...                         % 29
    P.ocvAtSOC100_V, ...                        % 30
    P.packCapacity_Ah, ...                      % 31
    P.packResistanceAt25C_Ohm, ...              % 32
    P.resistanceTempCoefficient_perK, ...       % 33
    P.maxDischargeCurrent_A, ...                % 34
    P.maxChargeCurrent_A, ...                   % 35
    P.maxDischargePower_W, ...                  % 36
    P.maxChargePower_W, ...                     % 37
    P.packThermalCapacity_JpK, ...               % 38
    P.packCoolingUA_WpK, ...                    % 39
    P.ambientTemperature_C, ...                 % 40
    P.auxiliaryPower_W, ...                     % 41
    P.minSOC, ...                               % 42
    P.maxSOC, ...                               % 43
    P.thermalDerateStart_C, ...                 % 44
    P.thermalSafe_C, ...                        % 45
    P.packNominalVoltage_V, ...                 % 46
    P.forwardSpeedFloor_mps, ...                % 47
    P.maxSteeringAngle_rad, ...                 % 48
    P.minRoadFriction, ...                      % 49
    P.maxRoadFriction, ...                      % 50
    P.maxRoadGrade_rad, ...                     % 51
    P.minPackTemperature_C, ...                 % 52
    P.maxPackTemperature_C, ...                 % 53
    P.maxForwardSpeed_mps, ...                  % 54
    P.maxAbsLateralSpeed_mps, ...               % 55
    P.maxAbsYawRate_radps ...                   % 56
    ];
end
