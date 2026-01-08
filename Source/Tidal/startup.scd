(
s.reboot { 
    // SuperCollider to UE5 OSC bridge: startup.scd script additions for SC
    // (file -> open startup file to edit in SC)
    
    // --- 1. AUDIO ROUTING ---
    // If you are using VB-Cable or BlackHole, uncomment and set the name exactly:
    // s.options.outDevice = "CABLE Input (VB-Audio Virtual Cable)";
    // s.options.outDevice = "BlackHole 16ch";

    // Standard Tidal settings
    s.options.numBuffers = 1024 * 256;
    s.options.memSize = 8192 * 32;
    s.options.maxNodes = 1024 * 32;
    s.options.numOutputBusChannels = 2;
    s.options.numInputBusChannels = 2;

    s.waitForBoot {
        ~dirt = SuperDirt(2, s);
        ~dirt.loadSoundFiles;

        // --- 2. START SUPERDIRT ---
        s.sync;
        ~dirt.start(57120, 0 ! 12);

        // --- 3. FROST BYTES VISUAL ENGINE ---

        // Define the target (UE5 on Localhost)
        ~frostAddr = NetAddr.new("127.0.0.1", 7001);

        // A. THE AUDIO ANALYZER SYNTH
        // Splits audio into Bass, Mids, Highs and sends amplitude data 30 times/sec
        SynthDef(\frost_analyzer, {
            |out_bus=0, target_rate=30|
            var input, mono;
            var bass, mids, highs;
            var bass_amp, mids_amp, highs_amp;

            // Listen to the main output
            input = In.ar(out_bus, 2);
            mono = Mix.new(input);

            // Crossovers
            bass = LPF.ar(mono, 150);
            mids = BPF.ar(mono, 1000, 1.5);
            highs = HPF.ar(mono, 3000);

            // Amplitude Following
            bass_amp = Amplitude.kr(bass, 0.01, 0.1);
            mids_amp = Amplitude.kr(mids, 0.01, 0.1);
            highs_amp = Amplitude.kr(highs, 0.01, 0.1);

            // Send internal OSC to Sclang
            SendReply.kr(Impulse.kr(target_rate), '/frost/internal_analysis', [bass_amp, mids_amp, highs_amp]);
        }).add;

		// B. THE BRIDGE (Forward Analysis to UE5)
        // We assign this to ~bridgeDef so we can turn it off directly
        ~bridgeDef = OSCdef(\frost_bridge, { |msg|
            // msg[3]=bass, msg[4]=mids, msg[5]=highs
            var b = (msg[3] * 3.0).clip(0.0, 1.0);
            var m = (msg[4] * 3.0).clip(0.0, 1.0);
            var h = (msg[5] * 3.0).clip(0.0, 1.0);

            ~frostAddr.sendMsg("/frost/analysis", b, m, h);
        }, '/frost/internal_analysis');

        // C. THE DENSITY CALCULATOR (Events Per Second)
        ~eventCounter = 0;
        ~dirt.receiveAction = { |e| ~eventCounter = ~eventCounter + 1; };

        // We assign this to ~densityTimer so we can stop it directly
        ~densityTimer = SkipJack({
            var density = (~eventCounter / 10.0).clip(0.0, 1.0);
            ~frostAddr.sendMsg("/frost/density", density);
            ~eventCounter = 0;
        }, 0.5, name: \frost_density, autostart: true);

        // D. THE MASTER SWITCH
        // True = Enable processing / False = Disable processing
        ~frost = { |state|
            if (state) {
                ~bridgeDef.enable;
                ~densityTimer.start;
                "❄️ FrostBytes: ACTIVE (Sending to UE5)".postln;
            } {
                ~bridgeDef.disable;
                ~densityTimer.stop;
                "❄️ FrostBytes: MUTED (No Network Traffic)".postln;
            };
        };

        // Start Muted by default to prevent error spam on launch
        ~frost.value(false);

        // Start the Analyzer Synth
        s.sync;
        ~analyzer = Synth.tail(s, \frost_analyzer);

        ("FROST BYTES ENGINE READY.").postln;
        ("Run '~frost.(true)' to start sending data.").postln;

    };
    s.latency = 0.3; // increase this if you get "late" messages
};
);