import QtQml
import IVX.Catalog

// Opened: what is wrong now, one fault explained, or what was before. It only shows: nothing here clears a fault.
Content {
    id: panel
    readonly property Faults faults: Faults { model: panel.model }
    property string page: "now"         // now, one, past
    property string chosen
    property var told: null             // the explanation of `chosen`; null: not here yet
    property var past: null
    property var manual: null           // what the manual says of `chosen`; null: not asked
    property string refusal
    line: faults.line
    onPageChanged: contentY = 0

    function ask(what, code, then) {
        refusal = ""
        model.call(what, {code: code}, (came, answer) => {
            if (!came || !answer.done) refusal = came ? qsTr("The car no longer knows this fault") : qsTr("No answer. Try again")
            else then(answer)
        })
    }
    function explain(code) {
        chosen = code
        told = null
        manual = null
        page = "one"
        ask("explain", code, answer => { if (chosen === code) told = answer })
    }
    function history() {
        past = null
        page = "past"
        ask("history", "", answer => past = answer)
    }

    Warn {
        objectName: "diagnostics.standIn"
        visible: panel.model.state.standIn === true
        text: qsTr("Stand-in: these faults are made up")
    }
    Button {
        objectName: "diagnostics.back"
        visible: panel.page !== "now"
        ghost: true
        text: qsTr("What is wrong now")
        onPressed: panel.page = "now"
    }
    Note {
        objectName: "diagnostics.refusal"
        visible: panel.page !== "now" && text !== ""
        text: panel.refusal
    }

    // ---- Now.
    Empty {
        objectName: "diagnostics.empty"
        visible: panel.page === "now" && text !== ""
        text: panel.faults.cars.length || !panel.faults.now.verdict ? "" : [
            panel.faults.now.verdict === "nothing reported" ? qsTr("The car has reported no fault.") : qsTr("Whether something is wrong is not known."),
            panel.faults.unheard ? qsTr("Not heard: %1.").arg(panel.faults.unheard) : "",
            qsTr("A light, a noise or a smell that you notice counts all the same: look it up in the car's manual.")].filter(Boolean).join(" ")
    }
    List {
        objectName: "diagnostics.fault"
        visible: panel.page === "now"
        items: panel.faults.items(panel.faults.cars)
        onChosen: key => panel.explain(key.split("/")[0])
    }
    Note {
        objectName: "diagnostics.more"
        visible: panel.page === "now" && (panel.faults.now.more ?? 0) > 0
        text: qsTr("The car counts %1 more that it does not name").arg(panel.faults.now.more ?? 0)
    }
    Heading {
        visible: panel.page === "now" && ours.items.length > 0
        text: qsTr("This screen's own software")
    }
    List {
        id: ours
        objectName: "diagnostics.ours"
        visible: panel.page === "now"
        choosable: false
        items: panel.faults.items(panel.faults.all.filter(f => f.origin === "this unit"))
    }
    Button {
        objectName: "diagnostics.history"
        visible: panel.page === "now"
        ghost: true
        text: qsTr("What was before")
        onPressed: panel.history()
    }

    // ---- One.
    Heading {
        objectName: "diagnostics.title"
        visible: panel.page === "one" && text !== ""
        text: panel.told ? panel.faults.name(panel.told.fault) : ""
    }
    Note {
        objectName: "diagnostics.drive"
        visible: panel.page === "one" && panel.told !== null
        text: panel.told ? [panel.told.present ? panel.faults.drive(panel.told.fault) : panel.told.fault.status === "last heard" ? qsTr("Not known whether it is still there") : qsTr("Not there now"),
                             panel.told.fault.code.includes(".") ? "" : panel.told.fault.code, panel.told.fault.by]  // a signal's path says nothing to a person
                           .filter(Boolean).join(" · ") : ""
    }
    Text {
        objectName: "diagnostics.words"
        visible: panel.page === "one" && panel.told !== null
        text: panel.told?.words || qsTr("Nobody here knows what this code means. A workshop does: tell them the code.")
    }
    Text {
        objectName: "diagnostics.advice"
        visible: panel.page === "one" && text !== ""
        text: panel.told?.advice ?? ""
    }
    Note {
        objectName: "diagnostics.came"
        visible: panel.page === "one" && text !== ""
        text: panel.told && panel.told.came.length ? qsTr("When it came: %1").arg(panel.told.came.map(v => [v.name.replace(/_/g, " "), v.value, v.unit].filter(Boolean).join(" ")).join(", ")) : ""
    }
    Note {
        objectName: "diagnostics.times"
        visible: panel.page === "one" && text !== ""
        text: panel.told ? [panel.told.fault.since ? qsTr("Seen since %1").arg(panel.told.fault.since) : "", panel.told.times > 1 ? qsTr("%1 times so far").arg(panel.told.times) : ""].filter(Boolean).join(" · ") : ""
    }

    Button {
        objectName: "diagnostics.manual"
        visible: panel.page === "one" && panel.told !== null && panel.told.explained && panel.manual === null
        ghost: true
        text: qsTr("What the manual says")
        onPressed: {
            const code = panel.chosen
            panel.ask("manual", code, answer => { if (panel.chosen === code) panel.manual = answer })
        }
    }
    Heading {
        objectName: "diagnostics.manualPlace"
        visible: panel.page === "one" && text !== ""
        text: panel.manual?.place ?? ""
    }
    Text {
        objectName: "diagnostics.manualText"
        visible: panel.page === "one" && text !== ""
        text: panel.manual?.text ?? ""
    }
    Note {
        objectName: "diagnostics.manualNote"
        visible: panel.page === "one" && text !== ""
        text: !panel.manual ? "" : panel.manual.says === "something"
            ? [panel.manual.madeUp ? qsTr("The manual of a made-up car") : qsTr("The car's manual"), panel.manual.page ? qsTr("page %1").arg(panel.manual.page) : ""].filter(Boolean).join(", ")
            : ({"not in it": qsTr("The manual has nothing that fits this fault"), none: qsTr("This car's manual is not here"),
                unreadable: qsTr("The manual here cannot be read")})[panel.manual.says] ?? qsTr("The manual did not answer")
    }

    // ---- Before.
    Empty {
        objectName: "diagnostics.none"
        visible: panel.page === "past" && panel.past !== null && panel.past.episodes.length === 0
        text: qsTr("Nothing has been recorded since %1.").arg(panel.past?.since || qsTr("this unit began to look"))
    }
    List {
        objectName: "diagnostics.past"
        visible: panel.page === "past"
        items: (panel.past?.episodes ?? []).map((e, i) => ({
            key: `${i}/${e.code}`,
            name: e.title || qsTr("Fault %1").arg(e.code),
            words: [e.origin === "this unit" ? qsTr("this screen's software") : "", e.came || qsTr("time not known"), e.still ? qsTr("still there") : e.went ? qsTr("until %1").arg(e.went) : qsTr("nobody saw it go"),
                    ({parked: qsTr("parked"), ready: qsTr("ready to drive"), driving: qsTr("driving")})[e.carWas], e.outside === undefined ? "" : qsTr("%1° outside").arg(Math.round(e.outside))].filter(Boolean).join(" · ")
        }))
        onChosen: key => panel.explain(key.slice(key.indexOf("/") + 1))
    }
}
