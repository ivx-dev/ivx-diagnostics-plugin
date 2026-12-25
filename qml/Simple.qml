import QtQml
import IVX.Catalog

// In a third of the screen: what is wrong now, the worst of it, and what to do. What somebody has opened in the other face
// stays open there, and does not stand in the way of the worst here. Nothing in either face clears a fault.
Content {
    id: simple
    readonly property Faults faults: Faults { model: simple.model }
    readonly property var worst: faults.here[0] ?? faults.lost[0] ?? null
    readonly property Told told: Told { model: simple.model; faults: simple.faults; code: simple.worst?.code ?? "" }
    line: worst ? "" : faults.line

    Warn {
        objectName: "diagnostics.standIn"
        visible: simple.model.state.standIn === true
        text: qsTr("Stand-in: these faults are made up")
    }
    Empty {
        objectName: "diagnostics.empty"
        visible: !simple.worst && text !== ""
        text: simple.faults.empty
    }
    Heading {
        objectName: "diagnostics.title"
        visible: simple.worst !== null
        maximumLineCount: 4
        text: simple.worst ? simple.faults.name(simple.worst) : ""
    }
    Heading {
        objectName: "diagnostics.drive"
        visible: simple.worst !== null
        maximumLineCount: 4
        text: simple.worst ? simple.faults.how(simple.worst) : ""
    }
    Text {
        objectName: "diagnostics.advice"
        visible: text !== ""
        maximumLineCount: 20
        text: simple.told.advice || simple.told.words
    }
    Note {
        objectName: "diagnostics.more"
        visible: more > 0
        readonly property int more: Math.max(0, simple.faults.here.length - 1) + (simple.faults.now.more ?? 0)
        text: more === 1 ? qsTr("And one more: a wider view lists both") : qsTr("And %1 more: a wider view lists them").arg(more)
    }
}
