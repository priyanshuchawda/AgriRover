#include "fixture.h"

using namespace testkit;

namespace {

int I(FaultCode fault) { return static_cast<int>(fault); }
int I(CommandResult result) { return static_cast<int>(result); }
int I(AutoState state) { return static_cast<int>(state); }

void advance(Fixture& f, uint32_t now) {
  f.rover.setHeartbeat(now);
  f.rover.kick(now);
  f.rover.update(now);
}

void beginMission(Fixture& f, uint32_t now) {
  Command mode = command(2, Mode::Autonomous);
  TEST_ASSERT_EQUAL_INT(I(CommandResult::Accepted),
                        I(f.rover.submitCommand(mode, now)));
  Command start = command(3, Mode::Autonomous);
  start.startMission = true;
  TEST_ASSERT_EQUAL_INT(I(CommandResult::Accepted),
                        I(f.rover.submitCommand(start, now)));
  advance(f, now);
}

}  // namespace

void test_autonomous_mission_with_bounded_irrigation(void) {
  Fixture f;
  f.arm();
  beginMission(f, 10);

  advance(f, 60);
  advance(f, 70);
  TEST_ASSERT_EQUAL_INT(I(AutoState::Navigating),
                        I(f.rover.telemetry().autoState));

  advance(f, 170);
  advance(f, 220);
  advance(f, 280);
  advance(f, 340);
  advance(f, 350);
  TEST_ASSERT_EQUAL_UINT32(1, f.rover.telemetry().samplesCollected);

  advance(f, 400);
  advance(f, 410);
  TEST_ASSERT_TRUE(f.pump.state);
  TEST_ASSERT_FALSE(f.motors.movement != Movement::Stopped);
  TEST_ASSERT_FALSE(f.probe.deployed);

  advance(f, 450);
  advance(f, 460);
  TEST_ASSERT_FALSE(f.pump.state);

  advance(f, 510);
  advance(f, 560);
  advance(f, 570);
  TEST_ASSERT_EQUAL_INT(I(AutoState::MissionComplete),
                        I(f.rover.telemetry().autoState));
  TEST_ASSERT_EQUAL_INT(I(FaultCode::None), I(f.rover.telemetry().fault));
}

void test_wet_soil_skips_irrigation(void) {
  Fixture f;
  f.arm();
  f.sensors.next.moisture.value = 40.0f;
  beginMission(f, 10);

  for (uint32_t now = 60; now <= 600; now += 50) {
    advance(f, now);
    TEST_ASSERT_FALSE(f.pump.state);
  }
  TEST_ASSERT_EQUAL_INT(I(AutoState::MissionComplete),
                        I(f.rover.telemetry().autoState));
  TEST_ASSERT_EQUAL_UINT32(1, f.rover.telemetry().samplesCollected);
}

void test_obstacle_stops_forward_motion(void) {
  Fixture f;
  f.arm();
  beginMission(f, 10);
  advance(f, 60);

  f.sensors.next.distance.value = 10.0f;
  advance(f, 70);
  TEST_ASSERT_EQUAL_INT(I(AutoState::ObstacleStopped),
                        I(f.rover.telemetry().autoState));
  TEST_ASSERT_TRUE(f.motors.isStopped());
  TEST_ASSERT_FALSE(f.pump.state);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::None), I(f.rover.telemetry().fault));
}

void test_mission_timeout_latches_fault(void) {
  Config config = validConfig();
  config.missionMaxMs = 100u;
  Fixture f(config);
  f.arm();
  beginMission(f, 10);
  advance(f, 60);
  advance(f, 200);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::MissionTimeout),
                        I(f.rover.telemetry().fault));
  TEST_ASSERT_TRUE(f.rover.telemetry().faultLatched);
  TEST_ASSERT_TRUE(f.motors.isStopped());
}

void test_sample_count_bounds_mission(void) {
  Config config = validConfig();
  config.missionMaxSamples = 2u;
  Fixture f(config);
  f.arm();
  f.sensors.next.moisture.value = 40.0f;
  beginMission(f, 10);

  for (uint32_t now = 60; now <= 860; now += 50) {
    advance(f, now);
  }
  TEST_ASSERT_EQUAL_UINT32(2, f.rover.telemetry().samplesCollected);
  TEST_ASSERT_EQUAL_INT(I(AutoState::MissionComplete),
                        I(f.rover.telemetry().autoState));
}

void test_sample_complete_is_observable_and_estop_safe(void) {
  Fixture f;
  f.arm();
  beginMission(f, 10);

  advance(f, 60);
  advance(f, 70);
  advance(f, 170);
  advance(f, 220);
  advance(f, 280);
  advance(f, 340);
  advance(f, 350);
  advance(f, 400);
  advance(f, 410);
  advance(f, 450);
  advance(f, 460);
  advance(f, 510);
  advance(f, 560);

  TEST_ASSERT_EQUAL_INT(I(AutoState::SampleComplete),
                        I(f.rover.telemetry().autoState));
  f.rover.requestEmergencyStop(560);
  advance(f, 570);
  TEST_ASSERT_EQUAL_INT(I(AutoState::EmergencyStopped),
                        I(f.rover.telemetry().autoState));
  TEST_ASSERT_EQUAL_INT(I(FaultCode::EmergencyStop),
                        I(f.rover.telemetry().fault));
  TEST_ASSERT_TRUE(f.motors.isStopped());
  TEST_ASSERT_FALSE(f.pump.state);
}

void test_irrigation_cooldown_blocks_second_watering(void) {
  Config config = validConfig();
  config.missionMaxSamples = 2u;
  config.irrigationCooldownMs = 500u;
  config.missionMaxMs = 3000u;
  Fixture f(config);
  f.arm();
  beginMission(f, 10);

  uint32_t risingEdges = 0;
  bool previousPump = false;
  for (uint32_t now = 60; now <= 950; now += 50) {
    advance(f, now);
    const bool pump = f.pump.state;
    if (pump && !previousPump) {
      ++risingEdges;
    }
    previousPump = pump;
    if (now >= 500) {
      TEST_ASSERT_FALSE(pump);  // cooldown still active on the second sample
    }
  }
  TEST_ASSERT_EQUAL_UINT32(1, risingEdges);
  TEST_ASSERT_EQUAL_UINT32(2, f.rover.telemetry().samplesCollected);
}
