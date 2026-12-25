#pragma once
#include "lib/DiagnosticsView_netgraph.hh"
#include "system/diagnostics/diagnostics.pb.h"

#include "View.h"

namespace system_diagnostics {

struct DiagnosticsInView {
    using Ref = netgraph::DiagnosticsPluginRef;
    using State = system_diagnostics_DiagnosticsState;
    using Tell = std::function<void(const State&)>;

    static std::optional<State> read(Ref& plugin);
    static QVariantMap map(const State& s);
    static std::optional<QVariantMap> act(Ref& plugin, const ivx::ViewCall& call, const Tell& tell);
};

struct DiagnosticsViewState {
    ivx::View<DiagnosticsInView> view;
};

}  // namespace system_diagnostics
