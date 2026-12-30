import "../../Library" as LibraryComponent
import "../../PlayedTracks"
import Mixxx 1.0 as Mixxx
import QtQuick

// The library sources of the booth skin: the same sources as the shared
// library (Library/SourceTree.qml), with fewer columns and rows drawn like
// the track list of a player. The cells of the selected row tell the
// browser about the track (infoTarget), for its info panel.
Mixxx.LibrarySourceTree {
    id: root

    // The BoothBrowse that shows these sources
    property var infoTarget: null

    readonly property LibraryComponent.KeyMatches keyMatches: LibraryComponent.KeyMatches {
    }

    readonly property Mixxx.TrackListColumn positionColumn: Mixxx.TrackListColumn {
        columnIdx: Mixxx.TrackListColumn.SQLColumns.Position
        label: "#"
        preferredWidth: 40

        delegate: TextCell {
            alignRight: true
            dim: true
        }
    }

    // The default columns with the position after the cover
    function playlistColumns() {
        const columns = [];
        for (let i = 0; i < root.defaultColumns.length; ++i) {
            columns.push(root.defaultColumns[i]);
            if (i === 0) {
                columns.push(root.positionColumn);
            }
        }
        return columns;
    }

    defaultColumns: [
        Mixxx.TrackListColumn {
            columnIdx: Mixxx.TrackListColumn.SQLColumns.Album
            preferredWidth: 40
            role: Mixxx.TrackListColumn.Role.Cover

            delegate: RowCell {
                id: coverCell

                Image {
                    anchors.fill: parent
                    anchors.margins: 3
                    asynchronous: true
                    fillMode: Image.PreserveAspectCrop
                    source: cover_art
                }
                Binding {
                    property: "cover"
                    restoreMode: Binding.RestoreNone
                    target: root.infoTarget
                    value: cover_art
                    when: selected && !!root.infoTarget
                }
            }
        },
        Mixxx.TrackListColumn {
            autoHideWidth: 700
            columnIdx: Mixxx.TrackListColumn.SQLColumns.Title
            label: qsTr("WAVEFORM")
            preferredWidth: 130

            delegate: RowCell {
                LibraryComponent.TrackWaveform {
                    anchors.fill: parent
                    anchors.margins: 4
                    waveform: waveform_art ?? ""
                }
            }
        },
        Mixxx.TrackListColumn {
            columnIdx: Mixxx.TrackListColumn.SQLColumns.Title
            fillSpan: 3
            label: qsTr("TRACK")
            role: Mixxx.TrackListColumn.Role.Title

            delegate: TextCell {
                infoKey: "title"
            }
        },
        Mixxx.TrackListColumn {
            autoHideWidth: 560
            columnIdx: Mixxx.TrackListColumn.SQLColumns.Artist
            fillSpan: 2
            label: qsTr("ARTIST")
            role: Mixxx.TrackListColumn.Role.Artist

            delegate: TextCell {
                dim: true
                infoKey: "artist"
            }
        },
        Mixxx.TrackListColumn {
            autoHideWidth: 700
            columnIdx: Mixxx.TrackListColumn.SQLColumns.Genre
            label: qsTr("GENRE")
            preferredWidth: 120

            delegate: TextCell {
                dim: true
            }
        },
        Mixxx.TrackListColumn {
            columnIdx: Mixxx.TrackListColumn.SQLColumns.Bpm
            label: "BPM"
            preferredWidth: 66

            delegate: TextCell {
                alignRight: true
                infoKey: "bpm"
            }
        },
        Mixxx.TrackListColumn {
            columnIdx: Mixxx.TrackListColumn.SQLColumns.Key
            label: qsTr("KEY")
            preferredWidth: 58

            delegate: KeyCell {
            }
        },
        Mixxx.TrackListColumn {
            autoHideWidth: 760
            columnIdx: Mixxx.TrackListColumn.SQLColumns.DateAdded
            label: qsTr("ADDED")
            preferredWidth: 96

            delegate: TextCell {
                alignRight: true
                dim: true
                infoKey: "added"
            }
        }
    ]

    Mixxx.LibraryAllTrackSource {
        columns: root.defaultColumns
        label: qsTr("All...")
    }
    Mixxx.LibraryFeatureSource {
        columns: root.playlistColumns()
        feature: Mixxx.LibraryFeatureSource.Feature.Playlists
    }
    Mixxx.LibraryFeatureSource {
        columns: root.defaultColumns
        feature: Mixxx.LibraryFeatureSource.Feature.Crates
    }
    Mixxx.LibraryFeatureSource {
        columns: root.playlistColumns()
        feature: Mixxx.LibraryFeatureSource.Feature.History
    }
    Mixxx.LibraryFeatureSource {
        columns: root.defaultColumns
        feature: Mixxx.LibraryFeatureSource.Feature.Browse
    }
    Mixxx.LibraryFeatureSource {
        columns: root.playlistColumns()
        feature: Mixxx.LibraryFeatureSource.Feature.Rekordbox
    }
    Mixxx.LibraryFeatureSource {
        columns: root.defaultColumns
        feature: Mixxx.LibraryFeatureSource.Feature.EngineDJ
    }
    Mixxx.LibraryFeatureSource {
        columns: root.defaultColumns
        feature: Mixxx.LibraryFeatureSource.Feature.Recordings
    }

    // [AI-GENERATED] A track on a deck is written in a pale olive green, one
    // that was played already in vivid green [AI-GENERATED]
    readonly property color loadedColor: "#6a9e1f"
    readonly property color playedColor: "#20d420"

    // A cell of a track row: dark rows, the selected one lit in grey. Tap
    // selects and offers the decks, double tap loads (see BoothBrowse.loadRow), long press opens
    // the track menu.
    component RowCell: Rectangle {
        id: rowCell

        readonly property var caps: capabilities
        // [AI-GENERATED] See PlayedTracks.qml [AI-GENERATED]
        readonly property bool loaded: PlayedTracks.isLoaded(file_url)
        readonly property bool played: PlayedTracks.wasPlayed(file_url)

        // [AI-GENERATED] Grey, so that both greens are clear on the selected row [AI-GENERATED]
        readonly property color rowColor: selected ? "#34373c" : (row % 2 === 0 ? "#0c0d0f" : "#16181b")

        color: rowCell.rowColor
        implicitHeight: 40

        LibraryComponent.Track {
            anchors.fill: parent
            capabilities: rowCell.caps

            tap.onDoubleTapped: {
                // [AI-GENERATED] Not the menu of a single tap [AI-GENERATED]
                root.infoTarget?.cancelLoadMenu();
                tableView.selectionModel.selectRow(row);
                if (root.infoTarget) {
                    root.infoTarget.loadSelected(tableView);
                } else {
                    tableView.loadSelectedTrackIntoNextAvailableDeck(false);
                }
            }
            tap.onTapped: (eventPoint, button) => {
                tableView.selectionModel.selectRow(row);
                // [AI-GENERATED] The choice of the deck, once it can't become
                // a double tap. A finger has no button. [AI-GENERATED]
                if (button !== Qt.RightButton) {
                    root.infoTarget?.openLoadMenu(eventPoint.scenePosition);
                }
            }
        }
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            color: "#000000"
            height: 1
        }
    }
    component TextCell: RowCell {
        id: textCell

        property bool alignRight: false
        property bool dim: false
        readonly property color plainColor: textCell.loaded ? root.loadedColor : (textCell.played ? root.playedColor : (selected ? "#ffffff" : (textCell.dim ? "#9a9ea6" : "#e6e8eb")))
        property color textColor: textCell.plainColor
        // The info panel field this column fills, if any
        property string infoKey: ""

        Text {
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            color: textCell.textColor
            elide: Text.ElideRight
            font.pixelSize: 15
            horizontalAlignment: textCell.alignRight ? Text.AlignRight : Text.AlignLeft
            text: display ?? ""
            verticalAlignment: Text.AlignVCenter
        }
        Binding {
            property: textCell.infoKey
            restoreMode: Binding.RestoreNone
            target: root.infoTarget
            value: display ?? ""
            when: selected && !!root.infoTarget && textCell.infoKey.length > 0
        }
    }
    // [AI-GENERATED] Bright green for the keys that mix with a deck: the same
    // key or a harmonic match [AI-GENERATED]
    component KeyCell: TextCell {
        id: keyCell

        readonly property bool match: root.keyMatches.level(display) > 0

        color: keyCell.match ? "#00ff00" : keyCell.rowColor
        infoKey: "key"
        textColor: keyCell.match ? "#000000" : keyCell.plainColor
    }
}
