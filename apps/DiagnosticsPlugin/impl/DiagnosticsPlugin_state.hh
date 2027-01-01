#pragma once

#include "lib/DiagnosticsPlugin_netgraph.hh"
#include "system/diagnostics/diagnostics.pb.h"

#include "Attach.h"
#include "Broker.h"
#include "Picture.h"
#include "impl/Poll.h"

#include <memory>
#include <string>

namespace system_diagnostics {

struct DiagnosticsPluginState {
    std::string start;
    std::shared_ptr<const diag::Codes> standard;            // the standard codes; none: not named
    diag::Codes codes;                                      // the car's; empty: no table was given
    std::unique_ptr<diag::History> history;
    std::unique_ptr<ivx::vehicle::Broker> vehicle;          // reads, and has no token to set; none: no address was given
    std::unique_ptr<Poll<diag::Answer>> car, unit;
    std::unique_ptr<Poll<std::string>> carState;
    diag::Picture picture;                                  // what `now` was made of
    bool real = false, kept = true;
    system_diagnostics_DiagnosticsState now{};              // with its stamp
    std::string told;                                       // what it said, but for its stamp
    std::string openCode;                                   // what a person has opened in the view
    bool openManual = false;
    std::unique_ptr<ivx::plugin::Attach> core, nina;
};

}  // namespace system_diagnostics
