#include "Services.h"

#include "NodeRef.hh"
#include "system/diagnostic_source/diagnostic_source.pb.h"
#include "system/services/sm/sm.pb.h"

THEIA_DECLARE_REMOTE_CODEC(system_diagnostic_source_SourceFaultsGet)
THEIA_DECLARE_REMOTE_CODEC(system_diagnostic_source_SourceFaults)
THEIA_DECLARE_REMOTE_CODEC(system_diagnostic_source_SourceDetailGet)
THEIA_DECLARE_REMOTE_CODEC(system_diagnostic_source_SourceDetail)
THEIA_DECLARE_REMOTE_CODEC(system_services_sm_SmEmpty)
THEIA_DECLARE_REMOTE_CODEC(system_services_sm_SmStateMsg)

namespace system_diagnostics {
namespace {

namespace rt = ::theia::runtime;

struct Source { static constexpr const char* kNodeName = "diagnostic_source"; };
struct StateManagement { static constexpr const char* kNodeName = "sm_daemon"; };
constexpr uint32_t SourceType = 0xd0495203;  // ivx manifests/addresses.yaml

template <class Reply, uint32_t Instance, class Request> std::optional<Reply> ask(const Request& request, int ms) {
    rt::RemoteRef<Source, SourceType, Instance> source;
    if (!source.connect(200)) return std::nullopt;
    const auto r = rt::call<Reply>(source, request, 0, ms);
    return r.tag == rt::CallTag::Reply ? std::optional<Reply>(r.reply) : std::nullopt;
}

diag::Status status(system_diagnostic_source_SourceFaultStatus s) {
    switch (s) {
    case system_diagnostic_source_SourceFaultStatus_SourceFaultStatus_SOURCE_FAULT_PRESENT: return diag::Status::Present;
    case system_diagnostic_source_SourceFaultStatus_SourceFaultStatus_SOURCE_FAULT_STORED: return diag::Status::Stored;
    case system_diagnostic_source_SourceFaultStatus_SourceFaultStatus_SOURCE_FAULT_PENDING: return diag::Status::Pending;
    default: return diag::Status::Unknown;
    }
}

}  // namespace

std::optional<diag::Answer> faults(Service of) {
    const system_diagnostic_source_SourceFaultsGet get{};
    const auto is = of == Service::Car ? ask<system_diagnostic_source_SourceFaults, 0>(get, 700) : ask<system_diagnostic_source_SourceFaults, 1>(get, 700);
    if (!is) return std::nullopt;
    diag::Answer out;
    out.standIn = is->stand_in;
    out.more = is->more;
    switch (is->readiness) {
    case system_diagnostic_source_SourceReadiness_SourceReadiness_SOURCE_READY: out.heard = diag::Heard::Yes; break;
    case system_diagnostic_source_SourceReadiness_SourceReadiness_SOURCE_STARTING: out.heard = diag::Heard::Partly; break;
    default: out.heard = diag::Heard::No;
    }
    for (size_t i = 0; i < is->fault_count; ++i) {
        const auto& f = is->fault[i];
        if (*f.code) out.faults.push_back({f.code, diag::Origin::Unknown, f.unit, status(f.status)});
    }
    return out;
}

std::vector<Measure> detail(const std::string& code, const std::string& unit) {
    system_diagnostic_source_SourceDetailGet get{};
    if (code.size() >= sizeof get.code || unit.size() >= sizeof get.unit) return {};
    code.copy(get.code, sizeof get.code - 1);
    unit.copy(get.unit, sizeof get.unit - 1);
    std::vector<Measure> out;
    if (const auto is = ask<system_diagnostic_source_SourceDetail, 0>(get, 400); is && is->found)
        for (size_t i = 0; i < is->value_count; ++i) out.push_back({is->value[i].name, is->value[i].value, is->value[i].unit});
    return out;
}

std::optional<std::string> carState() {
    rt::RemoteRef<StateManagement, 0x8001000Du, 0u> sm;  // Theia's system/services/sm
    if (!sm.connect(300)) return std::nullopt;
    const auto r = rt::call<system_services_sm_SmStateMsg>(sm, system_services_sm_SmEmpty{}, 0, 700);
    if (r.tag != rt::CallTag::Reply) return std::nullopt;
    switch (r.reply.state) {
    case system_services_sm_SmState_SmState_PARKED: return "parked";
    case system_services_sm_SmState_SmState_READY: return "ready";
    case system_services_sm_SmState_SmState_DRIVING: return "driving";
    default: return "";
    }
}

}  // namespace system_diagnostics
