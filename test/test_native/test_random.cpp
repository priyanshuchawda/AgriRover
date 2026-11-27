#include "fixture.h"

using namespace testkit;

namespace {

uint32_t nextRandom(uint32_t& state) {
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}

bool stopped(Movement movement) { return movement == Movement::Stopped; }

void assertInvariants(const Fixture& f) {
  const Telemetry& t = f.rover.telemetry();
  if (t.faultLatched || t.arming != Arming::Armed) {
    TEST_ASSERT_TRUE(f.motors.isStopped());
    TEST_ASSERT_FALSE(f.pump.state);
  }
  if (!stopped(t.commanded.movement)) {
    TEST_ASSERT_TRUE(t.arming == Arming::Armed);
    TEST_ASSERT_FALSE(t.faultLatched);
    TEST_ASSERT_TRUE(f.probe.positionKnown());
    TEST_ASSERT_FALSE(f.probe.isDeployed());
  }
  if (t.commanded.pump) {
    TEST_ASSERT_TRUE(stopped(t.commanded.movement));
    TEST_ASSERT_FALSE(f.probe.isDeployed());
  }
}

}  // namespace

void test_randomized_commands_preserve_safety_invariants(void) {
  Fixture f;
  f.arm();
  uint32_t seed = 0x1234ABCDu;
  uint32_t now = 10;
  uint32_t id = 2;

  for (int step = 0; step < 500; ++step) {
    now += 50;
    f.sensors.next = healthy(now);
    f.rover.setHeartbeat(now);

    switch (nextRandom(seed) % 9u) {
      case 0: {
        Command cmd = command(id++, f.rover.telemetry().mode);
        cmd.movement = static_cast<Movement>(nextRandom(seed) % 5u);
        cmd.pwm = static_cast<uint8_t>(nextRandom(seed) % 129u);
        f.rover.submitCommand(cmd, now);
        break;
      }
      case 1: {
        Command cmd = command(id++, f.rover.telemetry().mode);
        cmd.probeDeploy = true;
        f.rover.submitCommand(cmd, now);
        break;
      }
      case 2: {
        Command cmd = command(id++, f.rover.telemetry().mode);
        cmd.arm = true;
        f.rover.submitCommand(cmd, now);
        break;
      }
      case 3: {
        Command cmd = command(id++, f.rover.telemetry().mode);
        cmd.disarm = true;
        f.rover.submitCommand(cmd, now);
        break;
      }
      case 4: {
        Command cmd = command(id++, f.rover.telemetry().mode);
        cmd.emergencyStop = true;
        f.rover.submitCommand(cmd, now);
        break;
      }
      case 5: {
        Command cmd = command(id++, f.rover.telemetry().mode);
        cmd.releaseEstop = true;
        f.rover.submitCommand(cmd, now);
        break;
      }
      case 6:
        if (f.rover.telemetry().faultLatched &&
            f.rover.telemetry().arming == Arming::FaultLatched) {
          f.rover.recover(now);
        }
        break;
      case 7:
        f.probe.known = (nextRandom(seed) % 4u) != 0u;
        break;
      case 8:
        f.sensors.next.battery.value =
            (nextRandom(seed) % 7u == 0u) ? 5.0f : 7.8f;
        break;
      default:
        break;
    }

    f.rover.kick(now);
    f.rover.update(now);
    assertInvariants(f);
  }
}
