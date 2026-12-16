/**
 * @file PID.cpp
 * @brief Fixed-step trapezoidal PID.
 * Contracts/examples are in PID.hpp. Optional output limits stop outward
 * integral growth. No clock reads, finite-value validation or synchronization.
 */
#include "PID.hpp"

float PID::u()
{
	if (_parameters.dt == 0.0f) return 0.0f;

	const float target = *_target;
	const float data = *_data;
	const float error = target - data;
	const bool active = error > _parameters.e_deadband || error < -_parameters.e_deadband;
	_derivative = active ? (error - _previous_error) / _parameters.dt : 0.0f;
	const float previous_integral = _integral;
	if (active && _parameters.ki != 0.0f) {
		_integral += (error + _previous_error) * 0.5f * _parameters.dt;
		ClampIntegral();
	}
	_previous_error = error;

	// Keep the clamped command for this sample. Undo only outward I steps.
	const float i = i_term();
	const float output = p_term() + i + d_term();
	if (output > _output_max) {
		if (i > _parameters.ki * previous_integral) _integral = previous_integral;
		return _output_max;
	}
	if (output < _output_min) {
		if (i < _parameters.ki * previous_integral) _integral = previous_integral;
		return _output_min;
	}
	return output;
}

void PID::Reset()
{
	_integral = 0.0f;
	_previous_error = 0.0f;
	_derivative = 0.0f;
}
