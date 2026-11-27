#include <cstdio>

#include "agrirover/api.h"
#include "agrirover/config.h"
#include "agrirover/mock_hardware.h"
#include "agrirover/rover.h"

using namespace agrirover;

namespace {

int failures = 0;

void check(bool condition, const char* label) {
  std::printf("  %-4s %s\n", condition ? "PASS" : "FAIL", label);
  if (!condition) {
    ++failures;
  }
}

// Scenario values only. These are NOT hardware specifications.
Config scenarioConfig() {
  Config config;
  config.moistureTargetPct = 35.0f;
  config.moistureHysteresisPct = 5.0f;
  config.irrigationNominalMs = 100u;
  config.irrigationMaxMs = 200u;
  config.irrigationCooldownMs = 100u;
  config.irrigationBudgetMs = 200u;
  config.obstacleStopCm = 25.0f;
  config.distancePlausibleMaxCm = 400.0f;
  config.lowBatteryV = 6.6f;
  config.batteryMaxV = 12.0f;
  config.sensorTimeoutMs = 1000u;
  config.watchdogTimeoutMs = 1000u;
  config.linkTimeoutMs = 1000u;
  config.maxMotorPwm = 128u;
  config.missionMaxMs = 5000u;
  config.missionMaxSamples = 2u;
  config.navigationStepMs = 100u;
  config.settlingMs = 50u;
  config.sampleWaitMs = 50u;
  config.soakMs = 50u;
  return config;
}

SensorSnapshot healthy(uint32_t timestampMs) {
  SensorSnapshot sensors;
  sensors.moisture.valid = true;
  sensors.moisture.value = 20.0f;
  sensors.moisture.timestampMs = timestampMs;
  sensors.temperature.valid = true;
  sensors.temperature.value = 27.4f;
  sensors.temperature.timestampMs = timestampMs;
  sensors.distance.valid = true;
  sensors.distance.value = 86.0f;
  sensors.distance.timestampMs = timestampMs;
  sensors.battery.valid = true;
  sensors.battery.value = 7.8f;
  sensors.battery.timestampMs = timestampMs;
  sensors.npk.valid = true;
  sensors.npk.nitrogen = 42;
  sensors.npk.phosphorus = 28;
  sensors.npk.potassium = 65;
  sensors.npk.timestampMs = timestampMs;
  return sensors;
}

struct Rig {
  Config config = scenarioConfig();
  MockSensors sensors;
  MockMotorDriver motors;
  MockPump pump;
  MockProbeServo probe;
  MockBuzzer buzzer;
  MockWatchdog watchdog;
  MockCommissioning commissioning;
  Rover rover;
  uint32_t now = 0;
  uint32_t commandId = 0;

  Rig() : rover(config, sensors, motors, pump, probe, buzzer, watchdog,
                commissioning) {
    sensors.next = healthy(0);
    if (!rover.begin(0)) {
      std::printf("configuration rejected\n");
    }
    rover.setLinkConnected(true, 0);
    rover.setHeartbeat(0);
    rover.kick(0);
    rover.update(0);
  }

  void arm() { rover.arm(now); }

  void setLinkConnected(bool connected, uint32_t timestampMs) {
    rover.setLinkConnected(connected, timestampMs);
  }

  Command next(Mode requestedMode = Mode::Manual) {
    Command cmd;
    cmd.id = ++commandId;
    cmd.mode = requestedMode;
    cmd.timestampMs = now;
    return cmd;
  }

  void move(Movement movementValue, uint8_t pwm = 80) {
    Command cmd = next();
    cmd.movement = movementValue;
    cmd.pwm = pwm;
    rover.submitCommand(cmd, now);
  }

  void mode(Mode value) { rover.submitCommand(next(value), now); }

  void startMission() {
    Command cmd = next(Mode::Autonomous);
    cmd.startMission = true;
    rover.submitCommand(cmd, now);
  }

  void fresh(uint32_t timestampMs) { sensors.next = healthy(timestampMs); }

  void tick(uint32_t timeMs) {
    now = timeMs;
    rover.setHeartbeat(now);
    rover.kick(now);
    rover.update(now);
  }

  void advanceTo(uint32_t targetMs) {
    while (now < targetMs) {
      const uint32_t nextTime = now + 50u < targetMs ? now + 50u : targetMs;
      fresh(nextTime);
      tick(nextTime);
    }
  }

  // Advance with a fixed moisture override so scenario conditions cannot be
  // lost when `fresh()` replaces the next sensor snapshot.
  void advanceTo(uint32_t targetMs, float moisturePct) {
    while (now < targetMs) {
      const uint32_t nextTime = now + 50u < targetMs ? now + 50u : targetMs;
      fresh(nextTime);
      sensors.next.moisture.value = moisturePct;
      tick(nextTime);
    }
  }
};

void report(const char* label, const Rig& rig) {
  const Telemetry& t = rig.rover.telemetry();
  std::printf("%-28s state=%-18s move=%-8s pump=%-3s fault=%-24s samples=%u\n",
              label, autoStateName(t.autoState), movementName(t.commanded.movement),
              t.commanded.pump ? "ON" : "OFF", faultName(t.fault),
              static_cast<unsigned>(t.samplesCollected));
}

void scenarioNormalMission() {
  std::puts("scenario: normal autonomous sampling");
  Rig rig;
  rig.arm();
  rig.mode(Mode::Autonomous);
  rig.startMission();
  rig.advanceTo(1600);
  report("normal mission", rig);
  check(rig.rover.telemetry().fault == FaultCode::None, "no fault");
  check(rig.rover.telemetry().samplesCollected >= 1, "sample collected");
  check(rig.rover.telemetry().autoState == AutoState::MissionComplete ||
            rig.rover.telemetry().autoState == AutoState::SampleComplete,
        "bounded mission reached completion path");
}

void scenarioWetSoil() {
  std::puts("scenario: wet soil requires no irrigation");
  Rig rig;
  rig.arm();
  rig.mode(Mode::Autonomous);
  rig.startMission();
  bool pumpSeen = false;
  for (uint32_t t = 50; t <= 1000; t += 50) {
    rig.fresh(t);
    rig.sensors.next.moisture.value = 40.0f;
    rig.tick(t);
    pumpSeen = pumpSeen || rig.pump.state;
  }
  report("wet soil", rig);
  check(!pumpSeen, "pump remains OFF");
}

void scenarioDrySoil() {
  std::puts("scenario: dry soil bounded irrigation");
  Rig rig;
  rig.arm();
  rig.mode(Mode::Autonomous);
  rig.startMission();
  bool pumpSeen = false;
  uint32_t longestRunMs = 0;
  uint32_t runMs = 0;
  for (uint32_t t = 50; t <= 1600; t += 50) {
    rig.fresh(t);
    rig.tick(t);
    pumpSeen = pumpSeen || rig.pump.state;
    if (rig.pump.state) {
      runMs += 50u;
      if (runMs > longestRunMs) {
        longestRunMs = runMs;
      }
    } else {
      runMs = 0;
    }
  }
  report("dry soil", rig);
  check(pumpSeen, "irrigation commanded");
  check(!rig.pump.state, "irrigation bounded and stopped");
  check(longestRunMs <= rig.config.irrigationMaxMs,
        "pump runtime never exceeded the configured maximum");
}

void scenarioSensorFailures() {
  std::puts("scenario: sensor failures");
  Rig moisture;
  moisture.arm();
  moisture.mode(Mode::Autonomous);
  moisture.startMission();
  moisture.fresh(50);
  moisture.sensors.next.moisture.valid = false;
  moisture.tick(50);
  report("moisture disconnected", moisture);
  check(moisture.rover.telemetry().fault == FaultCode::InvalidSensorData,
        "moisture failure latched");

  Rig npk;
  npk.arm();
  npk.mode(Mode::Autonomous);
  npk.startMission();
  npk.fresh(50);
  npk.sensors.next.npk.valid = false;
  npk.tick(50);
  report("NPK failure", npk);
  check(npk.rover.telemetry().fault == FaultCode::InvalidSensorData,
        "NPK failure latched");

  Rig ultrasonic;
  ultrasonic.arm();
  ultrasonic.fresh(50);
  ultrasonic.sensors.next.distance.valid = false;
  ultrasonic.move(Movement::Forward);
  ultrasonic.tick(50);
  report("ultrasonic timeout", ultrasonic);
  check(ultrasonic.rover.telemetry().fault == FaultCode::UltrasonicTimeout,
        "ultrasonic failure latched");

  Rig stale;
  stale.arm();
  stale.fresh(1990);
  stale.tick(1990);
  stale.fresh(1990);
  stale.sensors.next.moisture.timestampMs = 1990;
  stale.move(Movement::Forward);
  stale.fresh(2000);
  stale.sensors.next.moisture.timestampMs = 1;
  stale.tick(2000);
  report("stale cached reading", stale);
  check(stale.rover.telemetry().fault == FaultCode::InvalidSensorData,
        "stale moisture rejected");

  Rig battery;
  battery.arm();
  battery.fresh(50);
  battery.sensors.next.battery.value = 5.0f;
  battery.move(Movement::Forward);
  battery.tick(50);
  report("low battery", battery);
  check(battery.rover.telemetry().fault == FaultCode::LowBattery,
        "low battery latched");
}

void scenarioObstacle() {
  std::puts("scenario: obstacle encountered");
  Rig rig;
  rig.arm();
  rig.mode(Mode::Autonomous);
  rig.startMission();
  rig.advanceTo(60);
  rig.fresh(70);
  rig.sensors.next.distance.value = 10.0f;
  rig.tick(70);
  report("obstacle stop", rig);
  check(rig.rover.telemetry().autoState == AutoState::ObstacleStopped,
        "autonomous state is ObstacleStopped");
  check(rig.motors.isStopped(), "motors stopped");
}

void scenarioActuatorFailures() {
  std::puts("scenario: actuator and probe failures");
  Rig motor;
  motor.arm();
  motor.motors.forceFailure = true;
  motor.move(Movement::Forward);
  motor.fresh(10);
  motor.tick(10);
  report("motor command failure", motor);
  check(motor.rover.telemetry().fault == FaultCode::ActuatorFailure,
        "actuator failure latched");
  check(motor.rover.telemetry().actuatorError, "actuator error reported");

  Rig pump;
  pump.arm();
  pump.mode(Mode::Autonomous);
  pump.startMission();
  pump.pump.forceFailure = true;
  pump.advanceTo(420);
  report("pump command failure", pump);
  check(pump.rover.telemetry().fault == FaultCode::ActuatorFailure,
        "pump failure latched");

  Rig probe;
  probe.arm();
  probe.fresh(20);
  probe.probe.deployed = true;
  probe.probe.known = false;
  probe.probe.jammed = true;
  probe.tick(20);
  probe.fresh(1200);
  probe.tick(1200);
  report("probe jammed", probe);
  check(probe.rover.telemetry().fault == FaultCode::ProbeRetractFailure,
        "probe retraction timeout latched");
}

void scenarioNetworkAndEstop() {
  std::puts("scenario: network loss, reconnection and emergency stop");
  Rig network;
  network.arm();
  network.fresh(10);
  network.move(Movement::Forward);
  network.setLinkConnected(false, 10);
  network.tick(10);
  report("network loss", network);
  check(network.rover.telemetry().fault == FaultCode::WifiLostDuringManual,
        "manual link loss latched");

  Rig reconnect;
  reconnect.arm();
  reconnect.fresh(10);
  reconnect.move(Movement::Forward);
  reconnect.rover.submitCommand(reconnect.next(), reconnect.now);
  reconnect.setLinkConnected(false, 10);
  reconnect.setLinkConnected(true, 20);
  reconnect.fresh(30);
  reconnect.tick(30);
  report("reconnect", reconnect);
  check(reconnect.motors.isStopped(), "reconnection causes no movement");

  Rig estop;
  estop.arm();
  estop.fresh(10);
  estop.move(Movement::Forward);
  const uint32_t holdsBefore = estop.probe.holdCalls;
  estop.tick(10);
  estop.rover.requestEmergencyStop(10);
  estop.tick(20);
  report("emergency stop", estop);
  check(estop.motors.isStopped() && !estop.pump.state,
        "actuators off on E-stop");
  check(estop.probe.holdCalls > holdsBefore, "servo held without movement");
}

void scenarioEstopInActiveStates() {
  std::puts("scenario: emergency stop from active mission states");
  struct Case { uint32_t timeMs; const char* label; };
  const Case cases[] = {
      {10u, "Preflight"},
      {60u, "Navigating"},
      {170u, "Settling"},
      {210u, "DeployingProbe"},
      {260u, "WaitingForSample"},
      {300u, "EvaluatingSoil"},
      {350u, "RetractingProbe"},
      {410u, "Irrigating"},
      {460u, "SoakDelay"},
      {550u, "SampleComplete"},
  };
  for (const Case& item : cases) {
    Rig rig;
    rig.arm();
    rig.mode(Mode::Autonomous);
    rig.startMission();
    rig.advanceTo(item.timeMs);
    const AutoState before = rig.rover.telemetry().autoState;
    rig.rover.requestEmergencyStop(item.timeMs);
    rig.fresh(item.timeMs + 10u);
    rig.tick(item.timeMs + 10u);
    const Telemetry& t = rig.rover.telemetry();
    std::printf("  estop@%-14s from=%-18s fault=%s\n", item.label,
                autoStateName(before), faultName(t.fault));
    check(t.fault == FaultCode::EmergencyStop, "E-stop latched");
    check(t.commanded.movement == Movement::Stopped && !t.commanded.pump,
          "actuators safe");
  }

  Rig obstacle;
  obstacle.arm();
  obstacle.mode(Mode::Autonomous);
  obstacle.startMission();
  obstacle.advanceTo(60);
  obstacle.fresh(70);
  obstacle.sensors.next.distance.value = 10.0f;
  obstacle.tick(70);
  const AutoState before = obstacle.rover.telemetry().autoState;
  obstacle.rover.requestEmergencyStop(70);
  obstacle.fresh(80);
  obstacle.tick(80);
  std::printf("  estop@%-14s from=%-18s fault=%s\n", "ObstacleStopped",
              autoStateName(before),
              faultName(obstacle.rover.telemetry().fault));
  check(before == AutoState::ObstacleStopped, "obstacle state reached");
  check(obstacle.rover.telemetry().fault == FaultCode::EmergencyStop,
        "E-stop latched");
  check(obstacle.motors.isStopped(), "actuators safe");
}

void scenarioTimerAndMissionLimits() {
  std::puts("scenario: timer rollover and mission timeout");

  Config rolloverConfig = scenarioConfig();
  MockSensors sensors;
  MockMotorDriver motors;
  MockPump pump;
  MockProbeServo probe;
  MockBuzzer buzzer;
  MockWatchdog watchdog;
  MockCommissioning commissioning;
  Rover rover(rolloverConfig, sensors, motors, pump, probe, buzzer, watchdog,
              commissioning);
  const uint32_t start = 0xFFFFFFF0u;
  sensors.next = healthy(start);
  rover.begin(start);
  rover.setLinkConnected(true, start);
  rover.setHeartbeat(start);
  rover.kick(start);
  rover.update(start);
  rover.arm(start);
  Command move;
  move.id = 2;
  move.mode = Mode::Manual;
  move.movement = Movement::Forward;
  move.pwm = 80;
  rover.submitCommand(move, start);
  sensors.next = healthy(20);
  rover.setHeartbeat(20);
  rover.kick(20);
  rover.update(20);
  std::printf("  timer rollover        fault=%s move=%s\n",
              faultName(rover.telemetry().fault),
              movementName(rover.telemetry().commanded.movement));
  check(rover.telemetry().fault == FaultCode::None, "rollover handled");
  check(rover.telemetry().commanded.movement == Movement::Forward,
        "movement valid across rollover");

  Config timeoutConfig = scenarioConfig();
  timeoutConfig.missionMaxMs = 200u;
  // Rig owns a Config copy used by Rover, so construct a dedicated rover.
  MockSensors tsensors;
  MockMotorDriver tmotors;
  MockPump tpump;
  MockProbeServo tprobe;
  MockBuzzer tbuzzer;
  MockWatchdog twatchdog;
  MockCommissioning tcommissioning;
  Rover trover(timeoutConfig, tsensors, tmotors, tpump, tprobe, tbuzzer,
               twatchdog, tcommissioning);
  tsensors.next = healthy(0);
  trover.begin(0);
  trover.setLinkConnected(true, 0);
  trover.setHeartbeat(0);
  trover.kick(0);
  trover.update(0);
  trover.arm(0);
  Command mode;
  mode.id = 2;
  mode.mode = Mode::Autonomous;
  trover.submitCommand(mode, 10);
  Command mission;
  mission.id = 3;
  mission.mode = Mode::Autonomous;
  mission.startMission = true;
  trover.submitCommand(mission, 10);
  for (uint32_t t = 50; t <= 400; t += 50) {
    tsensors.next = healthy(t);
    trover.setHeartbeat(t);
    trover.kick(t);
    trover.update(t);
  }
  std::printf("  mission timeout       fault=%s state=%s\n",
              faultName(trover.telemetry().fault),
              autoStateName(trover.telemetry().autoState));
  check(trover.telemetry().fault == FaultCode::MissionTimeout,
        "mission timeout latched");
}

}  // namespace

int main() {
  scenarioNormalMission();
  scenarioWetSoil();
  scenarioDrySoil();
  scenarioSensorFailures();
  scenarioObstacle();
  scenarioActuatorFailures();
  scenarioNetworkAndEstop();
  scenarioEstopInActiveStates();
  scenarioTimerAndMissionLimits();

  std::printf("simulation result: %s (%d failed checks)\n",
              failures == 0 ? "PASS" : "FAIL", failures);
  return failures == 0 ? 0 : 1;
}
