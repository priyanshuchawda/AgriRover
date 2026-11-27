#include "agrirover/autonomous.h"

namespace agrirover {

void AutonomousController::transition(AutoState next, uint32_t now) {
  state_ = next;
  stateTimer_.arm(now);
}

void AutonomousController::reset(uint32_t now) {
  state_ = AutoState::Disarmed;
  stateTimer_.clear();
  missionTimer_.clear();
  irrigationTimer_.clear();
  samples_ = 0;
  irrigationUsedMs_ = 0;
  irrigationPlannedMs_ = 0;
  cooldownTimer_.clear();
  cooldownActive_ = false;
  missionRunning_ = false;
  missionTimedOut_ = false;
  irrigationPending_ = false;
  (void)now;
}

void AutonomousController::start(uint32_t now) {
  if (state_ == AutoState::EmergencyStopped || state_ == AutoState::Fault) {
    return;
  }
  samples_ = 0;
  irrigationUsedMs_ = 0;
  irrigationPlannedMs_ = 0;
  cooldownTimer_.clear();
  cooldownActive_ = false;
  missionTimedOut_ = false;
  irrigationPending_ = false;
  missionRunning_ = true;
  missionTimer_.arm(now);
  transition(AutoState::Preflight, now);
}

void AutonomousController::stop(uint32_t now) {
  missionRunning_ = false;
  irrigationPending_ = false;
  irrigationTimer_.clear();
  transition(AutoState::Idle, now);
}

void AutonomousController::onFault(uint32_t now) {
  missionRunning_ = false;
  irrigationPending_ = false;
  irrigationTimer_.clear();
  transition(AutoState::Fault, now);
}

void AutonomousController::onEstop(uint32_t now) {
  missionRunning_ = false;
  irrigationPending_ = false;
  irrigationTimer_.clear();
  transition(AutoState::EmergencyStopped, now);
}

uint32_t AutonomousController::irrigationDuration(
    const SensorSnapshot& sensors) const {
  const float deficit = config_.moistureTargetPct - sensors.moisture.value;
  float fraction = deficit / config_.moistureTargetPct;
  if (fraction < 0.5f) {
    fraction = 0.5f;
  }
  if (fraction > 1.0f) {
    fraction = 1.0f;
  }
  uint32_t duration = static_cast<uint32_t>(
      static_cast<float>(config_.irrigationNominalMs) * fraction);
  if (duration < config_.irrigationNominalMs / 2u) {
    duration = config_.irrigationNominalMs / 2u;
  }
  if (duration > config_.irrigationMaxMs) {
    duration = config_.irrigationMaxMs;
  }
  const uint32_t remaining = config_.irrigationBudgetMs > irrigationUsedMs_
                                 ? config_.irrigationBudgetMs -
                                       irrigationUsedMs_
                                 : 0u;
  return duration < remaining ? duration : remaining;
}

void AutonomousController::update(uint32_t now, Arming arming,
                                  const SensorSnapshot& sensors,
                                  AutonomousOutput& out) {
  out = AutonomousOutput{};

  if (state_ == AutoState::Fault || state_ == AutoState::EmergencyStopped) {
    return;
  }
  if (arming != Arming::Armed) {
    if (state_ != AutoState::Disarmed) {
      transition(AutoState::Disarmed, now);
    }
    return;
  }
  if (state_ == AutoState::Disarmed) {
    return;
  }

  uint32_t missionAge = 0;
  if (missionRunning_ && elapsedSince(now, missionTimer_, missionAge) &&
      missionAge > config_.missionMaxMs) {
    missionTimedOut_ = true;
    missionRunning_ = false;
    irrigationTimer_.clear();
    irrigationPending_ = false;
    transition(AutoState::MissionComplete, now);
    return;  // no actuator output on the timeout tick
  }

  uint32_t elapsed = 0;
  elapsedSince(now, stateTimer_, elapsed);

  switch (state_) {
    case AutoState::Idle:
      if (missionRunning_) {
        transition(AutoState::Preflight, now);
      }
      break;

    case AutoState::Preflight: {
      const bool sensorsUsable =
          sensors.moisture.valid &&
          fresh(now, sensors.moisture.timestampMs, config_.sensorTimeoutMs) &&
          sensors.npk.valid &&
          fresh(now, sensors.npk.timestampMs, config_.sensorTimeoutMs) &&
          sensors.distance.valid &&
          fresh(now, sensors.distance.timestampMs, config_.sensorTimeoutMs);
      if (!sensorsUsable) {
        // Safety supervisor will latch the corresponding sensor fault.
        break;
      }
      if (elapsed >= config_.settlingMs) {
        transition(AutoState::Navigating, now);
      }
      break;
    }

    case AutoState::Navigating:
      // Front-facing sensing only: forward motion is allowed for a bounded
      // step. No blind reversing or turning is attempted as "safe avoidance".
      out.movement = Movement::Forward;
      out.pwm = static_cast<uint8_t>(config_.maxMotorPwm / 2u);
      if (sensors.distance.valid &&
          sensors.distance.value < config_.obstacleStopCm) {
        out.movement = Movement::Stopped;
        out.pwm = 0;
        transition(AutoState::ObstacleStopped, now);
      } else if (elapsed >= config_.navigationStepMs) {
        out.movement = Movement::Stopped;
        out.pwm = 0;
        transition(AutoState::Settling, now);
      }
      break;

    case AutoState::ObstacleStopped:
      // Stop until the obstacle clears; otherwise end the bounded mission.
      if (sensors.distance.valid &&
          sensors.distance.value >= config_.obstacleStopCm) {
        if (elapsed >= config_.settlingMs) {
          transition(AutoState::Navigating, now);
        }
      } else if (elapsed >= config_.missionMaxMs) {
        missionRunning_ = false;
        transition(AutoState::MissionComplete, now);
      }
      break;

    case AutoState::Settling:
      if (elapsed >= config_.settlingMs) {
        transition(AutoState::DeployingProbe, now);
      }
      break;

    case AutoState::DeployingProbe:
      out.probeDeploy = true;
      if (elapsed >= config_.settlingMs) {
        transition(AutoState::WaitingForSample, now);
      }
      break;

    case AutoState::WaitingForSample:
      out.probeDeploy = true;
      if (elapsed >= config_.sampleWaitMs) {
        transition(AutoState::EvaluatingSoil, now);
      }
      break;

    case AutoState::EvaluatingSoil: {
      out.probeDeploy = true;
      const bool moistureUsable =
          sensors.moisture.valid &&
          fresh(now, sensors.moisture.timestampMs, config_.sensorTimeoutMs) &&
          inRange(sensors.moisture.value, 0.0f, 100.0f);
      if (!moistureUsable) {
        break;
      }
      ++samples_;
      uint32_t cooldownAge = 0;
      const bool cooldownDone =
          !cooldownActive_ ||
          (elapsedSince(now, cooldownTimer_, cooldownAge) &&
           cooldownAge >= config_.irrigationCooldownMs);
      if (cooldownDone) {
        cooldownActive_ = false;
      }
      if (cooldownDone &&
          sensors.moisture.value <
              config_.moistureTargetPct - config_.moistureHysteresisPct &&
          irrigationUsedMs_ < config_.irrigationBudgetMs) {
        irrigationPlannedMs_ = irrigationDuration(sensors);
        if (irrigationPlannedMs_ > 0) {
          irrigationPending_ = true;
        }
      }
      // Retract first: pump and probe must never be active together.
      transition(AutoState::RetractingProbe, now);
      break;
    }

    case AutoState::Irrigating: {
      uint32_t irrigationAge = 0;
      out.pump = true;
      if (elapsedSince(now, irrigationTimer_, irrigationAge) &&
          irrigationAge >= irrigationPlannedMs_) {
        irrigationUsedMs_ += irrigationPlannedMs_;
        irrigationTimer_.clear();
        cooldownTimer_.arm(now);
        cooldownActive_ = true;
        transition(AutoState::SoakDelay, now);
      }
      break;
    }

    case AutoState::SoakDelay:
      if (elapsed >= config_.soakMs) {
        transition(AutoState::RetractingProbe, now);
      }
      break;

    case AutoState::RetractingProbe:
      // Retraction success is confirmed by the safety supervisor using
      // position feedback; this controller only commands and waits.
      if (elapsed >= config_.settlingMs) {
        if (irrigationPending_ && irrigationPlannedMs_ > 0) {
          irrigationPending_ = false;
          irrigationTimer_.arm(now);
          transition(AutoState::Irrigating, now);
        } else {
          transition(AutoState::SampleComplete, now);
        }
      }
      break;

    case AutoState::SampleComplete:
      // Hold for one update so dashboards and supervisors can observe a
      // completed sample before the next navigation step or mission end.
      if (elapsed > 0u) {
        if (samples_ >= config_.missionMaxSamples || !missionRunning_) {
          transition(AutoState::MissionComplete, now);
        } else {
          transition(AutoState::Navigating, now);
        }
      }
      break;

    case AutoState::MissionComplete:
    case AutoState::Disarmed:
    case AutoState::Fault:
    case AutoState::EmergencyStopped:
    default:
      break;
  }
}

}  // namespace agrirover
