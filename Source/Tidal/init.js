/**
 * FROST BYTES - CODE WALL BRIDGE
 * Pulsar init.js script for TidalCycles
 * 
 * Intercepts TidalCycles evaluation commands and broadcasts the
 * executed code block via UDP to Unreal Engine 5.
 *
 * Target: 127.0.0.1:7000 (UDP)
 */

const dgram = require('dgram');
const client = dgram.createSocket('udp4');

// Configuration must match the FrostBytes C++ CodeDisplaySubsystem
const UE5_CONFIG = {
    HOST: '127.0.0.1',
    PORT: 7000
};

// Helper function to transmit data
function broadcastToUE5(text) {
    if (!text) return;

    const message = Buffer.from(text);

    // Send UDP packet
    client.send(message, 0, message.length, UE5_CONFIG.PORT, UE5_CONFIG.HOST, (err) => {
        if (err) {
            console.error('[FrostBytes] UDP Send Error:', err);
        }
    });
}

// Global Event Listener
atom.commands.onDidDispatch((event) => {

    // List of commands that trigger a code update
    const validCommands = ['tidalcycles:eval', 'tidalcycles:eval-multi-line'];

    if (validCommands.includes(event.type)) {

        const editor = atom.workspace.getActiveTextEditor();
        if (!editor) return;

        let codeText = "";
        const ranges = editor.getSelectedBufferRanges();

        // Mimic how Tidal selects code to run:

        // Case 1: User has highlighted specific text
        if (ranges.length > 0 && !ranges[0].isEmpty()) {
            codeText = editor.getSelectedText();
        }
        // Case 2: No selection, grab the current paragraph/block
        else {
            const range = editor.getCurrentParagraphBufferRange();
            if (range) {
                codeText = editor.getTextInBufferRange(range);
            }
        }

        // Send to Unreal Engine
        if (codeText && codeText.trim().length > 0) {
            broadcastToUE5(codeText);
            console.log(`[FrostBytes] Sent ${codeText.length} bytes to UE5 Code Wall.`);
        }
    }
});

console.log("[FrostBytes] UDP Bridge Loaded. Targeting Port " + UE5_CONFIG.PORT);
