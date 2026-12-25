import QtQml
import IVX.Catalog

// From two thirds of the screen on: the list, and beside it the one that is open and what was before. Which one is open is in the
// state, so Simple.qml can take this one's place and give it back. It only shows: nothing here clears a fault.
Content {
    id: full
    readonly property Faults faults: Faults { model: full.model }
    readonly property Told told: Told {
        model: full.model
        faults: full.faults
        code: full.model.state.openCode || (full.faults.cars[0]?.code ?? "")     // nobody has chosen: the worst
        withManual: full.model.state.openManual === true
    }
    property var past: null
    line: faults.line

    readonly property var stateNow: model.state
    onStateNowChanged: Qt.callLater(history)
    Component.onCompleted: history()

    function history() {
        if (model.available) model.call("history", {code: ""}, (came, answer) => {
            if (typeof full !== "undefined" && full && came && answer.done) full.past = answer     // the other face may stand here by now
        })
    }
    function open(code, manual) { model.call("open", {code: code, manual: manual}) }

    Warn {
        objectName: "diagnostics.standIn"
        visible: full.model.state.standIn === true
        text: qsTr("Stand-in: these faults are made up")
    }
    Beside {
        first: [
            Empty {
                objectName: "diagnostics.empty"
                visible: !full.faults.here.length && !full.faults.lost.length && text !== ""
                text: full.faults.empty
            },
            List {
                objectName: "diagnostics.fault"
                items: full.faults.items(full.faults.cars).map(f => Object.assign(f, {on: f.key.split("/")[0] === full.told.code}))
                onChosen: key => full.open(key.split("/")[0], false)
            },
            Note {
                objectName: "diagnostics.more"
                visible: (full.faults.now.more ?? 0) > 0
                text: qsTr("The car counts %1 more that it does not name").arg(full.faults.now.more ?? 0)
            },
            Heading {
                visible: ours.items.length > 0
                text: qsTr("This screen's own software")
            },
            List {
                id: ours
                objectName: "diagnostics.ours"
                choosable: false
                items: full.faults.items(full.faults.all.filter(f => f.origin === "this unit"))
            }
        ]

        // ---- The one that is open.
        Heading {
            objectName: "diagnostics.title"
            visible: text !== ""
            maximumLineCount: 3
            text: full.told.title
        }
        Note {
            objectName: "diagnostics.refusal"
            visible: text !== ""
            text: full.told.code ? full.told.refusal : ""
        }
        Note {
            objectName: "diagnostics.drive"
            visible: text !== ""
            text: [full.told.drive, full.told.where].filter(Boolean).join(" · ")
        }
        Text {
            objectName: "diagnostics.words"
            visible: text !== ""
            maximumLineCount: 20
            text: full.told.words
        }
        Text {
            objectName: "diagnostics.advice"
            visible: text !== ""
            maximumLineCount: 20
            text: full.told.advice
        }
        Note {
            objectName: "diagnostics.came"
            visible: text !== ""
            text: full.told.came
        }
        Note {
            objectName: "diagnostics.times"
            visible: text !== ""
            text: full.told.times
        }
        Button {
            objectName: "diagnostics.manual"
            visible: full.told.of !== null && full.told.of.explained && !full.told.withManual
            ghost: true
            text: qsTr("What the manual says")
            onPressed: full.open(full.told.code, true)
        }
        Heading {
            objectName: "diagnostics.manualPlace"
            visible: text !== ""
            maximumLineCount: 3
            text: full.told.manual?.place ?? ""
        }
        Text {
            objectName: "diagnostics.manualText"
            visible: text !== ""
            maximumLineCount: 60    // the passage whole
            text: full.told.manual?.text ?? ""
        }
        Note {
            objectName: "diagnostics.manualNote"
            visible: text !== ""
            text: full.told.manualNote
        }

        // ---- Before.
        Heading {
            text: qsTr("What was before")
        }
        Empty {
            objectName: "diagnostics.none"
            visible: full.past !== null && full.past.episodes.length === 0
            text: qsTr("Nothing has been recorded since %1.").arg(full.past?.since || qsTr("this unit began to look"))
        }
        List {
            objectName: "diagnostics.past"
            items: (full.past?.episodes ?? []).map((e, i) => ({
                key: `${i}/${e.code}`,
                name: e.title || qsTr("Fault %1").arg(e.code),
                words: [e.origin === "this unit" ? qsTr("this screen's software") : "", e.came || qsTr("time not known"), e.still ? qsTr("still there") : e.went ? qsTr("until %1").arg(e.went) : qsTr("nobody saw it go"),
                        ({parked: qsTr("parked"), ready: qsTr("ready to drive"), driving: qsTr("driving")})[e.carWas], e.outside === undefined ? "" : qsTr("%1° outside").arg(Math.round(e.outside))].filter(Boolean).join(" · ")
            }))
            onChosen: key => full.open(key.slice(key.indexOf("/") + 1), false)
        }
    }
}
