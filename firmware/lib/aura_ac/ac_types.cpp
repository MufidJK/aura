#include "ac_types.h"

const char *acPowerStateText(AcPowerState power) {
  switch (power) {
    case AcPowerState::Unknown: return "unknown";
    case AcPowerState::Off:     return "off";
    case AcPowerState::On:      return "on";
  }
  return "?";
}

const char *acCommandText(AcCommand command) {
  switch (command) {
    case AcCommand::Off: return "off";
    case AcCommand::On:  return "on";
  }
  return "?";
}

const char *acSourceText(AcSource source) {
  switch (source) {
    case AcSource::Button:     return "button";
    case AcSource::Serial:     return "serial";
    case AcSource::Automation: return "automation";
    case AcSource::Network:    return "app";
  }
  return "?";
}
