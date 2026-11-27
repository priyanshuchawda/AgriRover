#include <unity.h>

// Ported core invariants (old suite, new API)
void test_config_validation_rejects_uncalibrated_values(void);
void test_safe_startup_defaults_to_off(void);
void test_emergency_stop_latches_until_released(void);
void test_invalid_readings_inhibit_irrigation(void);
void test_probe_interlock_blocks_movement(void);
void test_low_battery_disables_actuators(void);
void test_pump_overrun_forces_shutdown(void);
void test_ultrasonic_timeout_stops_rover(void);
void test_watchdog_timeout_is_detected(void);
void test_wifi_loss_in_manual_stops_rover(void);
void test_probe_retract_failure_is_detected(void);
void test_mode_selection_is_safe_while_disarmed(void);

// Safety regressions
void test_uncommissioned_board_never_actuates(void);
void test_estop_release_stays_disarmed_until_fresh_command(void);
void test_unknown_probe_position_blocks_movement(void);
void test_confirmed_probe_deployment_blocks_movement(void);
void test_conflicting_commands_are_rejected(void);
void test_actuator_failure_latches_and_reports_unconfirmed_state(void);
void test_fault_does_not_auto_clear_and_recovery_disarms(void);
void test_command_and_heartbeat_expire(void);
void test_replay_and_invalid_commands_rejected(void);
void test_retract_timeout_unknown_position(void);
void test_retract_timeout_still_deployed(void);
void test_sensor_timestamp_is_preserved_and_staleness_detected(void);
void test_nonfinite_and_out_of_range_readings_rejected(void);
void test_timer_rollover_is_safe(void);
void test_mode_transition_clears_pending_movement(void);
void test_watchdog_supervision_precedes_link_failure(void);
void test_estop_holds_servo_instead_of_retracting(void);

// Autonomous controller
void test_autonomous_mission_with_bounded_irrigation(void);
void test_wet_soil_skips_irrigation(void);
void test_obstacle_stops_forward_motion(void);
void test_mission_timeout_latches_fault(void);
void test_sample_count_bounds_mission(void);
void test_sample_complete_is_observable_and_estop_safe(void);
void test_irrigation_cooldown_blocks_second_watering(void);

// Bounded API gateway
void test_api_telemetry_json_has_bounded_complete_state(void);
void test_api_command_parser_is_strict(void);
void test_api_requires_session_and_csrf_for_commands(void);
void test_api_rejects_unknown_paths_and_rate_limits(void);

// Device-side policy
void test_device_auth_generates_and_verifies_setup_key(void);
void test_device_command_preparation_injects_id_and_csrf(void);
void test_device_forms_are_bounded_and_decoded(void);
void test_device_telemetry_augmentation_distinguishes_clocks(void);

// Hardware-independent driver logic (not wired to physical pins)
void test_l298n_logic_maps_movements_and_refuses_unconfigured(void);
void test_ultrasonic_acquisition_is_nonblocking_and_validates(void);
void test_servo_pulse_bounds_and_unknown_position(void);
void test_battery_and_moisture_conversions_reject_bad_calibration(void);
void test_oled_layout_is_bounded_and_safe(void);

// Bounded persistent storage
void test_storage_csv_has_bounded_complete_records(void);
void test_storage_recovers_corrupt_and_partial_records(void);
void test_storage_rotation_and_write_budget(void);

// Modbus RTU protocol
void test_modbus_crc_matches_known_vector(void);
void test_modbus_read_request_builder_is_bounded_and_strict(void);
void test_modbus_read_response_rejects_malformed_frames(void);
void test_modbus_exception_and_crc_failures_are_detected(void);
void test_modbus_accumulator_recovers_from_garbage_and_oversize(void);

// Deterministic randomized invariants
void test_randomized_commands_preserve_safety_invariants(void);

void setUp(void) {}
void tearDown(void) {}

int main(void) {
  UNITY_BEGIN();

  RUN_TEST(test_config_validation_rejects_uncalibrated_values);
  RUN_TEST(test_safe_startup_defaults_to_off);
  RUN_TEST(test_emergency_stop_latches_until_released);
  RUN_TEST(test_invalid_readings_inhibit_irrigation);
  RUN_TEST(test_probe_interlock_blocks_movement);
  RUN_TEST(test_low_battery_disables_actuators);
  RUN_TEST(test_pump_overrun_forces_shutdown);
  RUN_TEST(test_ultrasonic_timeout_stops_rover);
  RUN_TEST(test_watchdog_timeout_is_detected);
  RUN_TEST(test_wifi_loss_in_manual_stops_rover);
  RUN_TEST(test_probe_retract_failure_is_detected);
  RUN_TEST(test_mode_selection_is_safe_while_disarmed);

  RUN_TEST(test_uncommissioned_board_never_actuates);
  RUN_TEST(test_estop_release_stays_disarmed_until_fresh_command);
  RUN_TEST(test_unknown_probe_position_blocks_movement);
  RUN_TEST(test_confirmed_probe_deployment_blocks_movement);
  RUN_TEST(test_conflicting_commands_are_rejected);
  RUN_TEST(test_actuator_failure_latches_and_reports_unconfirmed_state);
  RUN_TEST(test_fault_does_not_auto_clear_and_recovery_disarms);
  RUN_TEST(test_command_and_heartbeat_expire);
  RUN_TEST(test_replay_and_invalid_commands_rejected);
  RUN_TEST(test_retract_timeout_unknown_position);
  RUN_TEST(test_retract_timeout_still_deployed);
  RUN_TEST(test_sensor_timestamp_is_preserved_and_staleness_detected);
  RUN_TEST(test_nonfinite_and_out_of_range_readings_rejected);
  RUN_TEST(test_timer_rollover_is_safe);
  RUN_TEST(test_mode_transition_clears_pending_movement);
  RUN_TEST(test_watchdog_supervision_precedes_link_failure);
  RUN_TEST(test_estop_holds_servo_instead_of_retracting);

  RUN_TEST(test_autonomous_mission_with_bounded_irrigation);
  RUN_TEST(test_wet_soil_skips_irrigation);
  RUN_TEST(test_obstacle_stops_forward_motion);
  RUN_TEST(test_mission_timeout_latches_fault);
  RUN_TEST(test_sample_count_bounds_mission);
  RUN_TEST(test_sample_complete_is_observable_and_estop_safe);
  RUN_TEST(test_irrigation_cooldown_blocks_second_watering);

  RUN_TEST(test_api_telemetry_json_has_bounded_complete_state);
  RUN_TEST(test_api_command_parser_is_strict);
  RUN_TEST(test_api_requires_session_and_csrf_for_commands);
  RUN_TEST(test_api_rejects_unknown_paths_and_rate_limits);

  RUN_TEST(test_device_auth_generates_and_verifies_setup_key);
  RUN_TEST(test_device_command_preparation_injects_id_and_csrf);
  RUN_TEST(test_device_forms_are_bounded_and_decoded);
  RUN_TEST(test_device_telemetry_augmentation_distinguishes_clocks);

  RUN_TEST(test_l298n_logic_maps_movements_and_refuses_unconfigured);
  RUN_TEST(test_ultrasonic_acquisition_is_nonblocking_and_validates);
  RUN_TEST(test_servo_pulse_bounds_and_unknown_position);
  RUN_TEST(test_battery_and_moisture_conversions_reject_bad_calibration);
  RUN_TEST(test_oled_layout_is_bounded_and_safe);

  RUN_TEST(test_storage_csv_has_bounded_complete_records);
  RUN_TEST(test_storage_recovers_corrupt_and_partial_records);
  RUN_TEST(test_storage_rotation_and_write_budget);

  RUN_TEST(test_modbus_crc_matches_known_vector);
  RUN_TEST(test_modbus_read_request_builder_is_bounded_and_strict);
  RUN_TEST(test_modbus_read_response_rejects_malformed_frames);
  RUN_TEST(test_modbus_exception_and_crc_failures_are_detected);
  RUN_TEST(test_modbus_accumulator_recovers_from_garbage_and_oversize);

  RUN_TEST(test_randomized_commands_preserve_safety_invariants);

  return UNITY_END();
}
