import Mixxx 1.0 as Mixxx
import QtQuick

// The keys that mix with the tracks on the first two decks, for the key
// column of the track lists
QtObject {
    id: root

    readonly property Mixxx.ControlProxy deck1Key: Mixxx.ControlProxy {
        group: "[Channel1]"
        key: "visual_key"
    }
    readonly property Mixxx.ControlProxy deck2Key: Mixxx.ControlProxy {
        group: "[Channel2]"
        key: "visual_key"
    }
    // By the text shown in the key column: 2 for the key of a deck, 1 for a
    // harmonic match
    readonly property var levels: root.findMatches([deck1Key.value, deck2Key.value])

    // The match of a key text, 0 for none
    function level(keyText) {
        return root.levels[(keyText ?? "").toString().trim()] ?? 0;
    }

    // Compares two Lancelot keys, e.g. "8A" and "9A"
    function compareLancelotKeys(deckKey, trackKey) {
        if (deckKey === trackKey) {
            return 2;
        }
        const deckNumber = parseInt(deckKey);
        const trackNumber = parseInt(trackKey);
        if (deckKey.slice(-1) !== trackKey.slice(-1)) {
            // Relative major/minor
            return deckNumber === trackNumber ? 1 : 0;
        }
        // One step on the wheel, where 12 is followed by 1
        const distance = Math.abs(deckNumber - trackNumber);
        return distance === 1 || distance === 11 ? 1 : 0;
    }

    function findMatches(deckKeys) {
        const lancelotNotation = 3;
        const matches = {};
        for (const deckKey of deckKeys) {
            // The deck controls hold a number, 0 without a key
            const deckText = Mixxx.KeyUtils.keyToString(deckKey, lancelotNotation);
            if (deckText === "") {
                continue;
            }
            for (let key = 1; key <= 24; ++key) {
                const lancelotText = Mixxx.KeyUtils.keyToString(key, lancelotNotation);
                const level = root.compareLancelotKeys(deckText, lancelotText);
                if (level === 0) {
                    continue;
                }
                // The column uses the notation of the preferences
                for (const text of [lancelotText, Mixxx.KeyUtils.keyToString(key)]) {
                    matches[text] = Math.max(matches[text] ?? 0, level);
                }
            }
        }
        return matches;
    }
}
