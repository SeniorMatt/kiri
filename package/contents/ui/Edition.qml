import QtQml

// Which build this is. The KDE Store package (make package) replaces this file with one that says light: true, so
// the script knows it came without the compiled effects; install.sh installs the package/ folder as it is, and its
// copy of this file is what turns the light version's offer to install the full one off again.
QtObject {
    readonly property bool light: false
}
