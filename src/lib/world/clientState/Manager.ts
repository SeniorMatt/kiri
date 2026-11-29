namespace ClientState {
    export class Manager {
        private state: State;

        constructor(initialState: State) {
            this.state = initialState;
        }

        public setState(constructNewState: () => State, passFocus: FocusPassing.Type) {
            if (this.state instanceof Shell) {
                return; // Plasma's own windows stay as they are
            }
            this.state.destroy(passFocus);
            this.state = constructNewState();
        }

        public getState() {
            return this.state;
        }

        public destroy(passFocus: FocusPassing.Type) {
            this.state.destroy(passFocus);
        }
    }

    export interface State {
        destroy(passFocus: FocusPassing.Type): void;
    }
}
