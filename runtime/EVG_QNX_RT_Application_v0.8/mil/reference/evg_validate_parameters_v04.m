function [valid, reasonCode] = evg_validate_parameters_v04(p)
%EVG_VALIDATE_PARAMETERS Validate the 56-element EVG parameter vector.
% Run once at model/application initialisation. Code-generation compatible.
%
% reasonCode: 0 valid; 1 length; 2 nonfinite; 3 mass/geometry;
% 4 aero/rolling; 5 tyre stiffness; 6 gear ratios; 7 gear efficiency;
% 8 motor envelope; 9 motor efficiencies; 10 OCV; 11 battery parameters;
% 12 SOC; 13 thermal thresholds; 14 model-domain parameters.

valid = false;
reasonCode = uint32(0);

if numel(p) ~= 56
    reasonCode = uint32(1);
    return;
end
if any(~isfinite(p(:)))
    reasonCode = uint32(2);
    return;
end

if any(p([1 2 3 4 5 6 7]) <= 0) || ...
        abs(p(3)+p(4)-p(5)) > 1.0e-6*max(p(5),1.0)
    reasonCode = uint32(3);
    return;
end
if any(p([8 9 10]) < 0)
    reasonCode = uint32(4);
    return;
end
if any(p([11 12]) <= 0)
    reasonCode = uint32(5);
    return;
end
if any(p([13 14]) <= 0)
    reasonCode = uint32(6);
    return;
end
if p(15) <= 0 || p(15) > 1
    reasonCode = uint32(7);
    return;
end
if any(p([16 17 18 19 22 23 24 25]) <= 0) || ...
        p(36) < 0 || p(37) < 0
    reasonCode = uint32(8);
    return;
end
if any(p([20 21 26 27]) <= 0) || any(p([20 21 26 27]) > 1)
    reasonCode = uint32(9);
    return;
end
if p(28) <= 0 || p(29) <= p(28) || p(30) <= p(29)
    reasonCode = uint32(10);
    return;
end
if p(31) <= 0 || p(32) <= 0 || p(33) < 0 || ...
        p(34) <= 0 || p(35) <= 0 || p(38) <= 0 || ...
        p(39) < 0 || p(41) < 0 || p(46) <= 0
    reasonCode = uint32(11);
    return;
end
if p(42) < 0 || p(43) > 1 || p(42) >= p(43)
    reasonCode = uint32(12);
    return;
end
if p(44) >= p(45)
    reasonCode = uint32(13);
    return;
end
if p(47) <= 0 || p(48) <= 0 || p(48) >= pi/2 || ...
        p(49) <= 0 || p(50) < p(49) || ...
        p(51) < 0 || p(51) >= pi/2 || ...
        p(52) <= -273.15 || p(52) >= p(53) || ...
        p(54) <= p(47) || p(55) <= 0 || p(56) <= 0 || ...
        p(40) < p(52) || p(40) > p(53) || ...
        p(44) < p(52) || p(45) > p(53) || ...
        p(32)*(1.0+p(33)*(min(p(52),25.0)-25.0)) <= 0.0
    reasonCode = uint32(14);
    return;
end

valid = true;
reasonCode = uint32(0);
end
