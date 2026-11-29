namespace ClientState {
    // Plasma's own windows: Kiri never lays out, moves or decorates them
    export class Shell implements State {
        public destroy(passFocus: FocusPassing.Type) {}
    }
}
