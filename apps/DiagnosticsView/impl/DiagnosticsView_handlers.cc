#include "lib/DiagnosticsView.hh"

#include "lib/ivx_plugin_codecs.hh"

namespace system_diagnostics {

namespace rt = ::theia::runtime;

namespace {

QString word(DiagnosticsHeard h) { return h == DIAG_HEARD ? "heard" : h == DIAG_PARTLY ? "partly" : "not heard"; }
QString word(DiagnosticsVerdict v) { return v == DIAG_NOTHING_REPORTED ? "nothing reported" : v == DIAG_SOMETHING_WRONG ? "something wrong" : "not known"; }
QString word(DiagnosticsOrigin o) { return o == DIAG_CAR ? "car" : o == DIAG_SIGNAL ? "signal" : o == DIAG_THIS_UNIT ? "this unit" : ""; }
QString word(DiagnosticsStatus s) { return s == DIAG_PRESENT ? "present" : s == DIAG_STORED ? "stored" : s == DIAG_PENDING ? "pending" : s == DIAG_LAST_HEARD ? "last heard" : ""; }
QString word(DiagnosticsWeight w) { return w == DIAG_NOW ? "now" : w == DIAG_WHEN_PARKED ? "parked" : w == DIAG_NOTE ? "note" : ""; }
QString word(DiagnosticsDrive d) { return d == DIAG_STOP_SAFELY ? "stop" : d == DIAG_DRIVE_CAREFULLY ? "carefully" : d == DIAG_DRIVE_ON ? "on" : ""; }

QVariantMap map(const system_diagnostics_DiagnosticsFault& f) {
    const auto text = [](const char* s) { return QString::fromUtf8(s); };
    return {{"code", text(f.code)}, {"origin", word(f.origin)}, {"by", text(f.said_by)}, {"status", word(f.status)}, {"explained", f.explained},
            {"title", text(f.title)}, {"weight", word(f.weight)}, {"drive", word(f.drive)}, {"part", text(f.part)}, {"place", text(f.place)}, {"since", text(f.since)}};
}

template <class M> bool code(M& m, const ivx::ViewCall& call) {
    const auto said = call.arguments["code"].toString().toUtf8();
    if (size_t(said.size()) >= sizeof m.code) return false;
    std::copy(said.begin(), said.end(), m.code);
    return true;
}

}  // namespace

std::optional<DiagnosticsState> DiagnosticsInView::read(Ref& plugin) {
    const auto r = rt::call<DiagnosticsState>(plugin, DiagnosticsNow{}, 0, 1000);
    if (r.tag != rt::CallTag::Reply) return std::nullopt;
    return r.reply;
}

QVariantMap DiagnosticsInView::map(const State& s) {
    QVariantList faults;
    for (size_t i = 0; i < s.fault_count; ++i) faults.append(system_diagnostics::map(s.fault[i]));
    return {{"standIn", s.stand_in}, {"verdict", word(s.verdict)}, {"car", word(s.car)}, {"signals", word(s.car_signals)}, {"thisUnit", word(s.this_unit)},
            {"faults", faults}, {"more", s.more}, {"openCode", QString::fromUtf8(s.open_code)}, {"openManual", s.open_manual}};
}

std::optional<QVariantMap> DiagnosticsInView::act(Ref& plugin, const ivx::ViewCall& call, const Tell& tell) {
    if (call.operation == QLatin1String("open")) {
        DiagnosticsOpen m{};
        if (!code(m, call)) return QVariantMap{{"done", false}};
        m.manual = call.arguments["manual"].toBool();
        const auto r = rt::call<DiagnosticsState>(plugin, m, 0, 1000);
        if (r.tag != rt::CallTag::Reply) return std::nullopt;
        tell(r.reply);
        return QVariantMap{{"done", true}};
    }
    if (call.operation == QLatin1String("explain")) {
        DiagnosticsExplain m{};
        if (!code(m, call)) return QVariantMap{{"done", false}};
        const auto r = rt::call<DiagnosticsExplanation>(plugin, m, 0, 1500);
        if (r.tag != rt::CallTag::Reply) return std::nullopt;
        const auto& is = r.reply;
        QVariantList came;
        for (size_t i = 0; i < is.when_it_came_count; ++i)
            came.append(QVariantMap{{"name", QString::fromUtf8(is.when_it_came[i].name)}, {"value", QString::fromUtf8(is.when_it_came[i].value)}, {"unit", QString::fromUtf8(is.when_it_came[i].unit)}});
        return QVariantMap{{"done", is.reason == system_ivx_plugin::PLUGIN_OK}, {"present", is.present}, {"explained", is.explained}, {"fault", system_diagnostics::map(is.fault)},
                           {"words", QString::fromUtf8(is.words)}, {"advice", QString::fromUtf8(is.advice)}, {"came", came}, {"times", is.times}};
    }
    if (call.operation == QLatin1String("manual")) {
        DiagnosticsManual m{};
        if (!code(m, call)) return QVariantMap{{"done", false}};
        const auto r = rt::call<DiagnosticsManualPassage>(plugin, m, 0, 1500);
        if (r.tag != rt::CallTag::Reply) return std::nullopt;
        const auto& is = r.reply;
        const auto says = is.says == DIAG_MANUAL_SAYS ? "something" : is.says == DIAG_MANUAL_NOT_IN_IT ? "not in it" : is.says == DIAG_MANUAL_NONE ? "none"
                          : is.says == DIAG_MANUAL_UNREADABLE ? "unreadable" : is.says == DIAG_MANUAL_NO_WORDS ? "no words" : "no answer";
        QVariantMap out{{"done", true}, {"says", says}, {"madeUp", is.made_up}, {"place", QString::fromUtf8(is.place)}, {"text", QString::fromUtf8(is.text)}};
        if (is.page_count) out["page"] = is.page[0];
        return out;
    }
    if (call.operation == QLatin1String("history")) {
        DiagnosticsHistory m{};
        if (!code(m, call)) return QVariantMap{{"done", false}};
        const auto r = rt::call<DiagnosticsPast>(plugin, m, 0, 1000);
        if (r.tag != rt::CallTag::Reply) return std::nullopt;
        QVariantList episodes;
        for (size_t i = 0; i < r.reply.episode_count; ++i) {
            const auto& e = r.reply.episode[i];
            QVariantMap one{{"code", QString::fromUtf8(e.code)}, {"origin", word(e.origin)}, {"title", QString::fromUtf8(e.title)}, {"came", QString::fromUtf8(e.came)},
                            {"went", QString::fromUtf8(e.went)}, {"still", e.there_still}, {"carWas", QString::fromUtf8(e.car_was)}};
            if (e.outside_celsius_count) one["outside"] = e.outside_celsius[0];
            episodes.append(one);
        }
        return QVariantMap{{"done", r.reply.reason == system_ivx_plugin::PLUGIN_OK}, {"episodes", episodes}, {"more", r.reply.more}, {"since", QString::fromUtf8(r.reply.kept_since)}};
    }
    return QVariantMap{{"done", false}};
}

void DiagnosticsView::init(DiagnosticsViewState& s) { s.view.init(*this); }
void DiagnosticsView::handle_cast(const DiagnosticsState& m, DiagnosticsViewState& s) { s.view.event(m); }
void DiagnosticsView::handle_info(const char* info, DiagnosticsViewState& s) { s.view.info(*this, info); }

}  // namespace system_diagnostics
