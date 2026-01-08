import { WebSocketServer } from 'ws';
import fetch from 'node-fetch';
import dotenv from 'dotenv';
import process from 'process';

/**
FROST BYTES - UE5/SCOPE BRIDGE
This is still very early alpha and not live production-ready!
 
 .env file required with the following content:

 # --- SERVER CONFIG ---
PORT=3000

# --- RUNPOD / SCOPE API ---
# The URL of your RunPod proxy (without the trailing /api/v1/...)
RUNPOD_URL=https://your.runpod.url
# Your RunPod API Key or Bearer Token
RUNPOD_AUTH=

# --- GENERATION SETTINGS ---
# Optional: Set a specific seed for reproducible results. 
# If left blank or commented out, the bridge will generate a random 32-bit seed.
# SEED=42

# --- LORA CONFIG ---
# Optional: Path to your .safetensors LoRA on the remote filesystem.
# If these are commented out, no LoRA parameters will be sent to the API.
LORA_PATH=/workspace/models/lora/MyCustomLoRA.safetensors
LORA_WGT=0.8

 */


// Load .env file
dotenv.config();

// --- CONFIGURATION ---
const BASE_URL = process.env.RUNPOD_URL ? process.env.RUNPOD_URL.replace(/\/$/, '') : null;
const API_KEY = process.env.RUNPOD_AUTH;
const PORT = process.env.PORT || 3000;

// LoRA & Seed Config
const LORA_PATH = process.env.LORA_PATH;
const LORA_WGT = parseFloat(process.env.LORA_WGT || "1.0");

// Validation
if (!BASE_URL || !API_KEY) {
    console.error("❌ ERROR: Missing Configuration (RUNPOD_URL/RUNPOD_AUTH).");
    process.exit(1);
}

// --- STATE ---
let ue5Socket = null;
let sessionId = null;
let pipelineReady = false;

const wss = new WebSocketServer({ port: PORT });
console.log(`❄️  FrostBytes Bridge listening on port ${PORT}`);

// --- API WRAPPER ---
// Strictly confirm headers
async function api(endpoint, method, body) {
    const url = `${BASE_URL}/api/v1/${endpoint}`;
    
    const opts = {
        method,
        headers: { 
            'Content-Type': 'application/json',
            'Authorization': `Bearer ${API_KEY}`
        }
    };
    if (body) opts.body = JSON.stringify(body);

    const res = await fetch(url, opts);
    if (!res.ok) {
        const text = await res.text();
        throw new Error(`API ${res.status}: ${text}`);
    }

    // --- Handle empty responses (204 No Content) ---
    const contentType = res.headers.get("content-type");
    if (res.status === 204 || !contentType || !contentType.includes("application/json")) {
        return {}; 
    }
    
    return await res.json();
}

// --- PIPELINE INIT ---
async function initializeRunPod() {
    console.log("⚙️  Configuring Pipeline...");

    // 1. Resolve Seed (32-bit pseudo-random if not in config)
    const activeSeed = (process.env.SEED && !isNaN(process.env.SEED)) 
    ? parseInt(process.env.SEED) 
    : Math.floor(Math.random() * 2147483647);
    
    // 2. Build Load Params
    const load_params = {
        height: 512,
        width: 512,
        seed: activeSeed,
        vace_enabled: false,
        vae_type: "wan"
    };

    // Only add LoRA parameters if LORA_PATH is specified
    if (LORA_PATH) {
        if (LORA_PATH) {
    load_params.loras = [{ path: LORA_PATH, scale: LORA_WGT }];
    load_params.lora_merge_mode = "runtime_peft"; 
}
        console.log(`🎨 Using LoRA: ${LORA_PATH} (Scale: ${LORA_WGT})`);
    }

    console.log(`🎲 Active Seed: ${activeSeed}`);

    // 3. Initiate Load
    try {
        await api('pipeline/load', 'POST', {
            pipeline_id: "longlive",
            load_params: load_params
        });
    } catch (e) {
        if (!e.message.includes("already loaded") && !e.message.includes("409")) {
            console.error("Pipeline Load Request Failed:", e.message);
        }
    }
    
    // 4. Poll Status (max 60s)
    for (let i = 0; i < 30; i++) {
        try {
            const status = await api('pipeline/status', 'GET');
            if (status.status === 'loaded') {
                console.log("✅ Pipeline Ready.");
                return true;
            } else if (status.status === 'error') {
                throw new Error(status.error || "Unknown pipeline error");
            }
        } catch (e) {
            console.log(`⏳ Waiting for pipeline... (${e.message})`);
        }
        await new Promise(r => setTimeout(r, 2000));
    }
    throw new Error("Pipeline Load Timeout");
}

// --- WEBSOCKET LOOP ---
wss.on('connection', async (ws) => {
    console.log("🔌 UE5 Connected.");
    ue5Socket = ws;

    try {
        await initializeRunPod();

        // Get ICE Servers
        const iceData = await api('webrtc/ice-servers', 'GET');
        const iceServers = iceData.iceServers.map(s => {
            const urls = Array.isArray(s.urls) ? s.urls : [s.urls];
            const tcpUrls = urls.map(u => 
                u.startsWith('turn:') && !u.includes('transport=tcp') ? u + '?transport=tcp' : u
            );
            return { ...s, urls: tcpUrls };
        });

        ws.send(JSON.stringify({ type: 'config', iceServers }));
        
    } catch (e) {
        console.error("Setup Failed:", e.message);
    }

    ws.on('message', async (raw) => {
        let msg;
        try { msg = JSON.parse(raw); } catch (e) { return; }

        // A. OFFER from UE5
        if (msg.type === 'offer') {
            console.log("🚀 Establishing WebRTC Session...");
            try {
                const answerData = await api('webrtc/offer', 'POST', {
                    sdp: msg.sdp,
                    type: "offer",
                    initialParameters: {
                        prompts: [{ 
                            text: msg.prompt || "vox_aurora, ethereal aurora borealis", 
                            weight: 1.0 
                        }],
                        prompt_interpolation_method: "linear",
                        denoising_step_list: [1000, 750, 500, 250],
                        manage_cache: true,
                        vace_enabled: false
                    }
                });
                
                sessionId = answerData.sessionId;
                pipelineReady = true;

                ws.send(JSON.stringify({ type: 'answer', sdp: answerData.sdp }));
                console.log("✅ Session Active:", sessionId);

            } catch (e) {
                console.error("WebRTC Handshake Failed:", e.message);
            }
        }

        // B. TRICKLE ICE
        else if (msg.type === 'iceCandidate') {
            if (sessionId) {
                api(`webrtc/offer/${sessionId}`, 'PATCH', {
                    candidates: [{
                        candidate: msg.candidate,
                        sdpMid: msg.sdpMid,
                        sdpMLineIndex: msg.sdpMLineIndex
                    }]
                }).catch(() => {});
            }
        }

        // C. PROMPT UPDATES
        else if (msg.type === 'transition') {
            if (!pipelineReady || !sessionId) {
                console.warn("⚠️ Ignoring transition: Session not yet ready for updates.");
                return;
            }
            console.log(`🎬 Transitioning to: "${msg.prompt.substring(0, 30)}..."`);
            api('webrtc/update', 'PATCH', {
                transition: {
                    target_prompts: [{ text: msg.prompt, weight: 1.0 }],
                    num_steps: msg.steps || 10,
                    temporal_interpolation_method: "linear"
                }
            }).catch(err => {
                console.error("❌ Transition API Error:", err.message);
            });
        }

        // D. RESTART PIPELINE
        // Allows UE5 to trigger a full pipeline reload without restarting the Bridge
        else if (msg.type === 'restartPipeline') {
            console.log("🔄 Restarting Pipeline per UE5 request...");
            try {
                await initializeRunPod();
                ws.send(JSON.stringify({ type: 'status', message: 'Pipeline Restarted' }));
            } catch (e) {
                console.error("Pipeline Restart Failed:", e.message);
            }
        }

        // E. UPDATE LORA STRENGTH
        // Requires lora_merge_mode: "runtime_peft" during the initial load
        else if (msg.type === 'updateLora') {
            api('webrtc/update', 'PATCH', {
                lora_scales: [{ path: LORA_PATH, scale: parseFloat(msg.scale) }]
            }).catch(console.error);
        }

        // F. RESET CACHE
        // Useful if the video starts ghosting or artifacts accumulate
        else if (msg.type === 'resetCache') {
            api('webrtc/update', 'PATCH', { 
                reset_cache: true
            }).catch(console.error);
        }
    });

    // --- CLEANUP LOGIC ---
async function endSession() {
    if (!sessionId) return;
    const sid = sessionId;
    sessionId = null; 
    console.log(`🛑 Terminating Session: ${sid}`);
    try {
        await api(`webrtc/offer/${sid}`, 'DELETE');
    } catch (e) {
        console.warn(`Clean exit failed for ${sid}:`, e.message);
    }
}

    ws.on('close', async () => {
        console.log("🔌 UE5 Disconnected.");
        if (sessionId) {
            await endSession(sessionId);
            sessionId = null; // clear it locally
            pipelineReady = false;
        }
    });
});