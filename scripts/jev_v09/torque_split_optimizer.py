"""Deterministic bounded-grid front/rear torque-split optimiser for v0.9.

Scope of this first implementation:
- straight-line operation with non-negative (forward) motor speeds;
- one signed total wheel-torque demand, split by beta in [0, 1];
- the same demand sign is allocated to both axles;
- motor torque, motor speed, and optional mechanical-power limits are checked;
- objective is DC-terminal power: both motor/inverter DC powers plus auxiliaries.

The optimiser evaluates N+1 candidates for N grid intervals, giving O(N)
execution time and O(1) candidate-storage memory. The optimiser is advisory.
It does not implement nonlinear battery feasibility, Guardian policy, tyre/yaw
constraints, or final actuator allocation. Those remain outside this Python
component and must be enforced by the C safety authority. Battery internal
losses are deliberately excluded from this first objective.
"""

from __future__ import annotations

from dataclasses import dataclass, field
from enum import Enum
import math
from numbers import Real

from .motor_loss import MotorLossModel


MAX_GRID_INTERVALS = 100_000


class OptimizationStatus(str, Enum):
    """Outcome of the bounded candidate search."""

    VALID = "VALID"
    INFEASIBLE = "INFEASIBLE"


def _finite_float(value: object, field_name: str) -> float:
    """Validate a real input and convert it to a finite float."""
    if isinstance(value, bool) or not isinstance(value, Real):
        raise TypeError(f"{field_name} must be a real number")
    try:
        converted = float(value)
    except (OverflowError, ValueError) as exc:
        raise ValueError(f"{field_name} must be finite and representable as a float") from exc
    if not math.isfinite(converted):
        raise ValueError(f"{field_name} must be finite")
    return converted


@dataclass(frozen=True, slots=True)
class DrivetrainParameters:
    """Per-axle fixed reduction and mechanical efficiency.

    Gear efficiency is used in the wheel-to-shaft torque conversion. The
    resulting shaft power already accounts for gear loss; the separately
    reported gear-loss fields are diagnostic and must not be added again.
    """

    front_gear_ratio: float = 9.0
    rear_gear_ratio: float = 9.0
    front_gear_efficiency: float = 0.97
    rear_gear_efficiency: float = 0.97

    def __post_init__(self) -> None:
        for name in ("front_gear_ratio", "rear_gear_ratio"):
            value = _finite_float(getattr(self, name), name)
            if value <= 0.0:
                raise ValueError(f"{name} must be greater than zero")
        for name in ("front_gear_efficiency", "rear_gear_efficiency"):
            value = _finite_float(getattr(self, name), name)
            if not 0.0 < value <= 1.0:
                raise ValueError(f"{name} must be in the interval (0, 1]")


@dataclass(frozen=True, slots=True)
class MotorOperatingLimits:
    """Advisory motor limits supplied by the caller.

    Torque values are motor-shaft torque magnitudes. Optional power values
    are shaft mechanical-power limits. These are configurable prototype limits,
    not validated production safety limits.
    """

    max_motoring_torque_nm: float
    max_regen_torque_nm: float
    max_angular_speed_rad_s: float
    max_motoring_mechanical_power_w: float | None = None
    max_regen_mechanical_power_w: float | None = None

    def __post_init__(self) -> None:
        for name in (
            "max_motoring_torque_nm",
            "max_regen_torque_nm",
            "max_angular_speed_rad_s",
        ):
            value = _finite_float(getattr(self, name), name)
            if value < 0.0:
                raise ValueError(f"{name} must be non-negative")
        if self.max_angular_speed_rad_s <= 0.0:
            raise ValueError("max_angular_speed_rad_s must be greater than zero")
        for name in ("max_motoring_mechanical_power_w", "max_regen_mechanical_power_w"):
            value = getattr(self, name)
            if value is not None:
                converted = _finite_float(value, name)
                if converted < 0.0:
                    raise ValueError(f"{name} must be non-negative")


@dataclass(frozen=True, slots=True)
class TorqueSplitCandidate:
    """Power and torque results for one feasible beta candidate."""

    beta: float
    front_wheel_torque_nm: float
    rear_wheel_torque_nm: float
    front_motor_torque_nm: float
    rear_motor_torque_nm: float
    front_mechanical_power_w: float
    rear_mechanical_power_w: float
    front_motor_loss_w: float
    rear_motor_loss_w: float
    front_motor_dc_power_w: float
    rear_motor_dc_power_w: float
    front_gear_loss_w: float
    rear_gear_loss_w: float
    auxiliary_power_w: float
    dc_terminal_power_w: float


@dataclass(frozen=True, slots=True)
class TorqueSplitOptimizationResult:
    """Search result; no candidate is returned when the grid is infeasible."""

    status: OptimizationStatus
    best_candidate: TorqueSplitCandidate | None
    candidate_count: int
    feasible_candidate_count: int
    grid_intervals: int
    rejection_reasons: tuple[str, ...] = field(default_factory=tuple)
    objective_name: str = "dc_terminal_power_w"
    feasibility_scope: str = "provided_motor_limits_only"


class TorqueSplitOptimizer:
    """Minimise instantaneous DC-terminal power over a bounded beta grid.

    For signed total wheel torque demand D:
        W_front = beta * D
        W_rear  = (1 - beta) * D

    Positive D denotes forward propulsion; negative D denotes regeneration.
    Both motor speeds must be non-negative (forward rotation). Reverse motion,
    mixed axle torque signs, steering/yaw allocation, and per-wheel vectoring
    are intentionally outside this first reference implementation.
    """

    def __init__(
        self,
        front_motor: MotorLossModel,
        rear_motor: MotorLossModel,
        front_limits: MotorOperatingLimits,
        rear_limits: MotorOperatingLimits,
        drivetrain: DrivetrainParameters | None = None,
        grid_intervals: int = 1000,
    ) -> None:
        if not isinstance(front_motor, MotorLossModel):
            raise TypeError("front_motor must be a MotorLossModel")
        if not isinstance(rear_motor, MotorLossModel):
            raise TypeError("rear_motor must be a MotorLossModel")
        if not isinstance(front_limits, MotorOperatingLimits):
            raise TypeError("front_limits must be MotorOperatingLimits")
        if not isinstance(rear_limits, MotorOperatingLimits):
            raise TypeError("rear_limits must be MotorOperatingLimits")
        if drivetrain is None:
            drivetrain = DrivetrainParameters()
        if not isinstance(drivetrain, DrivetrainParameters):
            raise TypeError("drivetrain must be DrivetrainParameters")
        if isinstance(grid_intervals, bool) or not isinstance(grid_intervals, int):
            raise TypeError("grid_intervals must be an integer")
        if not 1 <= grid_intervals <= MAX_GRID_INTERVALS:
            raise ValueError(f"grid_intervals must be between 1 and {MAX_GRID_INTERVALS}")

        self.front_motor = front_motor
        self.rear_motor = rear_motor
        self.front_limits = front_limits
        self.rear_limits = rear_limits
        self.drivetrain = drivetrain
        self.grid_intervals = grid_intervals

    @staticmethod
    def _shaft_torque(wheel_torque_nm: float, gear_ratio: float, efficiency: float) -> float:
        """Convert signed wheel torque to signed motor-shaft torque."""
        if wheel_torque_nm >= 0.0:
            return wheel_torque_nm / (gear_ratio * efficiency)
        return wheel_torque_nm * efficiency / gear_ratio

    @staticmethod
    def _gear_loss(
        wheel_torque_nm: float,
        motor_torque_nm: float,
        motor_speed_rad_s: float,
        gear_ratio: float,
    ) -> float:
        """Return non-negative mechanical gear loss for the operating point."""
        shaft_power = motor_torque_nm * motor_speed_rad_s
        wheel_speed = motor_speed_rad_s / gear_ratio
        wheel_power = wheel_torque_nm * wheel_speed
        return abs(shaft_power - wheel_power)

    @staticmethod
    def _limit_reasons(
        motor_name: str,
        shaft_torque_nm: float,
        motor_speed_rad_s: float,
        mechanical_power_w: float,
        limits: MotorOperatingLimits,
    ) -> list[str]:
        reasons: list[str] = []
        if motor_speed_rad_s > limits.max_angular_speed_rad_s:
            reasons.append(f"{motor_name}_speed_limit")
        if shaft_torque_nm > limits.max_motoring_torque_nm:
            reasons.append(f"{motor_name}_motoring_torque_limit")
        elif shaft_torque_nm < -limits.max_regen_torque_nm:
            reasons.append(f"{motor_name}_regen_torque_limit")
        if (
            limits.max_motoring_mechanical_power_w is not None
            and mechanical_power_w > limits.max_motoring_mechanical_power_w
        ):
            reasons.append(f"{motor_name}_motoring_power_limit")
        if (
            limits.max_regen_mechanical_power_w is not None
            and -mechanical_power_w > limits.max_regen_mechanical_power_w
        ):
            reasons.append(f"{motor_name}_regen_power_limit")
        return reasons

    def optimize(
        self,
        total_wheel_torque_demand_nm: float,
        front_motor_speed_rad_s: float,
        rear_motor_speed_rad_s: float,
        auxiliary_power_w: float = 0.0,
    ) -> TorqueSplitOptimizationResult:
        """Search beta in [0, 1] and return the lowest-power feasible candidate.

        The objective is the sum of front and rear motor/inverter DC powers
        plus auxiliary load. Gear loss is already reflected in the shaft torque
        conversion and is reported separately for diagnostics; adding it again
        would double-count it. Battery internal resistance/loss and nonlinear
        battery feasibility are not yet included in this B1.2 stage.
        """
        demand = _finite_float(total_wheel_torque_demand_nm, "total_wheel_torque_demand_nm")
        front_speed = _finite_float(front_motor_speed_rad_s, "front_motor_speed_rad_s")
        rear_speed = _finite_float(rear_motor_speed_rad_s, "rear_motor_speed_rad_s")
        auxiliary = _finite_float(auxiliary_power_w, "auxiliary_power_w")
        if front_speed < 0.0 or rear_speed < 0.0:
            raise ValueError("motor speeds must be non-negative; reverse operation is not in scope")
        if auxiliary < 0.0:
            raise ValueError("auxiliary_power_w must be non-negative")

        drivetrain = self.drivetrain
        # Keep only the current best candidate: O(1) candidate-storage memory.
        best: TorqueSplitCandidate | None = None
        best_power: float | None = None
        minimum_power: float | None = None
        feasible_count = 0
        rejection_reasons: set[str] = set()
        candidate_count = self.grid_intervals + 1

        for index in range(candidate_count):
            beta = index / self.grid_intervals
            front_wheel_torque = beta * demand
            rear_wheel_torque = (1.0 - beta) * demand

            front_motor_torque = self._shaft_torque(
                front_wheel_torque,
                drivetrain.front_gear_ratio,
                drivetrain.front_gear_efficiency,
            )
            rear_motor_torque = self._shaft_torque(
                rear_wheel_torque,
                drivetrain.rear_gear_ratio,
                drivetrain.rear_gear_efficiency,
            )
            front_mechanical_power = front_motor_torque * front_speed
            rear_mechanical_power = rear_motor_torque * rear_speed

            reasons = self._limit_reasons(
                "front",
                front_motor_torque,
                front_speed,
                front_mechanical_power,
                self.front_limits,
            )
            reasons.extend(self._limit_reasons(
                "rear",
                rear_motor_torque,
                rear_speed,
                rear_mechanical_power,
                self.rear_limits,
            ))
            if reasons:
                rejection_reasons.update(reasons)
                continue

            front_evaluation = self.front_motor.evaluate(front_motor_torque, front_speed)
            rear_evaluation = self.rear_motor.evaluate(rear_motor_torque, rear_speed)
            front_gear_loss = self._gear_loss(
                front_wheel_torque,
                front_motor_torque,
                front_speed,
                drivetrain.front_gear_ratio,
            )
            rear_gear_loss = self._gear_loss(
                rear_wheel_torque,
                rear_motor_torque,
                rear_speed,
                drivetrain.rear_gear_ratio,
            )

            # Motor shaft power already includes the mechanical work needed
            # to cover gear losses. Do not add the diagnostic gear losses again.
            dc_terminal_power = (
                front_evaluation.dc_power_w
                + rear_evaluation.dc_power_w
                + auxiliary
            )
            candidate = TorqueSplitCandidate(
                beta=beta,
                front_wheel_torque_nm=front_wheel_torque,
                rear_wheel_torque_nm=rear_wheel_torque,
                front_motor_torque_nm=front_motor_torque,
                rear_motor_torque_nm=rear_motor_torque,
                front_mechanical_power_w=front_evaluation.mechanical_power_w,
                rear_mechanical_power_w=rear_evaluation.mechanical_power_w,
                front_motor_loss_w=front_evaluation.loss_power_w,
                rear_motor_loss_w=rear_evaluation.loss_power_w,
                front_motor_dc_power_w=front_evaluation.dc_power_w,
                rear_motor_dc_power_w=rear_evaluation.dc_power_w,
                front_gear_loss_w=front_gear_loss,
                rear_gear_loss_w=rear_gear_loss,
                auxiliary_power_w=auxiliary,
                dc_terminal_power_w=dc_terminal_power,
            )
            feasible_count += 1

            # Track the minimum while retaining a deterministic balanced tie-break.
            tie_key = (abs(candidate.beta - 0.5), candidate.beta)
            if minimum_power is None or dc_terminal_power < minimum_power:
                minimum_power = dc_terminal_power
                if best is None or not math.isclose(
                    best_power, minimum_power, rel_tol=1e-12, abs_tol=1e-9
                ):
                    best = candidate
                    best_power = dc_terminal_power
                elif tie_key < (abs(best.beta - 0.5), best.beta):
                    best = candidate
                    best_power = dc_terminal_power
            elif math.isclose(
                dc_terminal_power, minimum_power, rel_tol=1e-12, abs_tol=1e-9
            ) and (best is None or tie_key < (abs(best.beta - 0.5), best.beta)):
                best = candidate
                best_power = dc_terminal_power

        if feasible_count == 0:
            return TorqueSplitOptimizationResult(
                status=OptimizationStatus.INFEASIBLE,
                best_candidate=None,
                candidate_count=candidate_count,
                feasible_candidate_count=0,
                grid_intervals=self.grid_intervals,
                rejection_reasons=tuple(sorted(rejection_reasons)),
            )

        return TorqueSplitOptimizationResult(
            status=OptimizationStatus.VALID,
            best_candidate=best,
            candidate_count=candidate_count,
            feasible_candidate_count=feasible_count,
            grid_intervals=self.grid_intervals,
            rejection_reasons=tuple(sorted(rejection_reasons)),
        )
