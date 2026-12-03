function [valid, reasonCode] = evg_validate_state_v04(x, p)
%EVG_VALIDATE_STATE Validate an EVG v0.4 eight-element state vector.
% reasonCode: 0 valid; 1 dimension; 2 nonfinite; 3 longitudinal-speed
% domain; 4 lateral/yaw domain; 5 SOC domain; 6 pack-temperature domain.

valid = false;
reasonCode = uint32(0);
if numel(x) ~= 8 || numel(p) ~= 56
    reasonCode = uint32(1);
    return;
end
if any(~isfinite(x(:))) || any(~isfinite(p(:)))
    reasonCode = uint32(2);
    return;
end
if x(1) < p(47) || x(1) > p(54)
    reasonCode = uint32(3);
    return;
end
if abs(x(2)) > p(55) || abs(x(3)) > p(56)
    reasonCode = uint32(4);
    return;
end
if x(7) < p(42) || x(7) > p(43)
    reasonCode = uint32(5);
    return;
end
if x(8) < p(52) || x(8) > p(53)
    reasonCode = uint32(6);
    return;
end
valid = true;
reasonCode = uint32(0);
end
