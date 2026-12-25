import QtQml

// What the card and the panel share: the state in a person's words.
QtObject {
    id: faults
    required property QtObject model

    readonly property var now: model.state
    readonly property var all: now.faults ?? []
    readonly property var cars: all.filter(f => f.origin !== "this unit")
    readonly property var here: cars.filter(f => f.status !== "stored" && f.status !== "last heard")
    readonly property var lost: cars.filter(f => f.status === "last heard")
    // One calm line, or the worst first. A car that could not be asked is never told as a good one.
    readonly property string line: {
        if (!now.verdict) return ""
        if (now.verdict === "nothing reported") return cars.length ? qsTr("Only faults from before, which the car remembers") : qsTr("The car has reported no fault")
        if (now.verdict === "not known" && lost.length) return qsTr("Last heard: %1").arg(name(lost[0]))
        if (now.verdict === "not known") return now.car === "partly" ? qsTr("The car is still being asked") : qsTr("The car cannot be asked now")
        const others = here.length - 1 + (now.more ?? 0)
        const first = here.length ? name(here[0]) : qsTr("The car reports a fault")
        return here.length && others > 0 ? qsTr("%1, and %2 more").arg(first).arg(others) : first
    }

    readonly property string unheard: [now.signals === "not heard" ? qsTr("the car's own signals") : "", now.thisUnit === "not heard" ? qsTr("this screen's own software") : ""].filter(Boolean).join(", ")

    // Of a car that has no fault to show: never a comfort.
    readonly property string empty: !now.verdict ? "" : [
        now.verdict !== "nothing reported" ? qsTr("Whether something is wrong is not known.") : cars.length ? qsTr("The car has reported only faults that it remembers from before.") : qsTr("The car has reported no fault."),
        unheard ? qsTr("Not heard: %1.").arg(unheard) : "",
        qsTr("A light, a noise or a smell that you notice counts all the same: look it up in the car's manual.")].filter(Boolean).join(" ")

    function name(f) { return f.title || (f.origin === "this unit" ? qsTr("Fault %1") : qsTr("Fault %1: not in this car's table")).arg(f.code) }
    function drive(f) {
        return ({on: qsTr("The car asks for no stop"), carefully: qsTr("Drive on carefully"), stop: qsTr("Stop where it is safe")})[f.drive]
            ?? qsTr("Not known whether to drive on")
    }
    function how(f) {
        return f.status === "stored" ? qsTr("over, only remembered") : f.status === "last heard" ? qsTr("so when it was last heard; not known now") : f.origin === "this unit" ? qsTr("this screen's software, not the car") : drive(f)
    }
    function items(which) {
        return which.map((f, i) => ({key: f.code + "/" + f.by, name: name(f), words: how(f), warn: f.status !== "stored" && (f.drive === "stop" || f.weight === "now")}))
    }
}
