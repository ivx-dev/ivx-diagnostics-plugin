import QtQml
import IVX.Catalog

// Home: one calm line, or the most serious fault.
Content {
    id: card
    readonly property Faults faults: Faults { model: card.model }
    line: faults.line
    standIn: card.model.state.standIn === true
}
