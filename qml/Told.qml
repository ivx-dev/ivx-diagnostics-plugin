import QtQml

// What the plugin tells of one fault, asked for anew when the state is another one or somebody opens another fault. Both faces
// use it, and neither keeps anything of its own.
QtObject {
    id: told
    required property QtObject model
    required property Faults faults
    property string code                // whose; empty: none
    property bool withManual: false
    property var of: null               // the explanation; null: not here yet
    property var manual: null           // what the manual says; null: not asked, or not here yet
    property string refusal

    readonly property var stateNow: model.state
    onStateNowChanged: Qt.callLater(ask)
    onCodeChanged: { of = null; manual = null; Qt.callLater(ask) }
    onWithManualChanged: { manual = null; Qt.callLater(ask) }
    Component.onCompleted: ask()

    function ask() {
        if (!code || !model.available) return
        const mine = code
        model.call("explain", {code: mine}, (came, answer) => {
            if (typeof told === "undefined" || !told || told.code !== mine) return     // another fault, or another face by now
            told.refusal = !came ? qsTr("No answer. Try again") : answer.done ? "" : qsTr("The car no longer knows this fault")
            told.of = came && answer.done ? answer : null
        })
        if (withManual && !manual) model.call("manual", {code: mine}, (came, answer) => {
            if (typeof told !== "undefined" && told && told.code === mine && told.withManual) told.manual = came && answer.done ? answer : {says: "no answer"}
        })
    }

    readonly property string title: of ? faults.name(of.fault) : ""
    readonly property string drive: !of ? "" : of.present ? faults.drive(of.fault) : of.fault.status === "last heard" ? qsTr("Not known whether it is still there") : qsTr("Not there now")
    readonly property string where: of ? [of.fault.code.includes(".") ? "" : of.fault.code, of.fault.by].filter(Boolean).join(" · ") : ""   // a signal's path says nothing to a person
    readonly property string words: of ? of.words || qsTr("Nobody here knows what this code means. A workshop does: tell them the code.") : ""
    readonly property string advice: of?.advice ?? ""
    readonly property string came: of && of.came.length ? qsTr("When it came: %1").arg(of.came.map(v => [v.name.replace(/_/g, " "), v.value, v.unit].filter(Boolean).join(" ")).join(", ")) : ""
    readonly property string times: of ? [of.fault.since ? qsTr("Seen since %1").arg(of.fault.since) : "", of.times > 1 ? qsTr("%1 times so far").arg(of.times) : ""].filter(Boolean).join(" · ") : ""
    readonly property string manualNote: !manual ? "" : manual.says === "something"
        ? [manual.madeUp ? qsTr("The manual of a made-up car") : qsTr("The car's manual"), manual.page ? qsTr("page %1").arg(manual.page) : ""].filter(Boolean).join(", ")
        : ({"not in it": qsTr("The manual has nothing that fits this fault"), none: qsTr("This car's manual is not here"),
            unreadable: qsTr("The manual here cannot be read")})[manual.says] ?? qsTr("The manual did not answer")
}
