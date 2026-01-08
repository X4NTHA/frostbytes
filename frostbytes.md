***

# Frost Bytes: Setup Guide

## System Architecture
Before setting up, understand how data flows through the system:
1.  **Audio & Logic:** You code in **Pulsar**, sending instructions to **SuperCollider** (TidalCycles).
2.  **Analysis:** SuperCollider analyzes frequency bands (Bass/Mids/Highs) and sends data via **OSC** to **Unreal Engine**.
3.  **Visuals:** Unreal Engine (C++) smooths this data to drive reactive materials (Lights/Fogs).
4.  **AI Video:** Unreal sends prompt updates via **WebSocket** to a local **Node.js Server**.
5.  **Cloud Bridge:** Node.js proxies these requests to **RunPod**, which generates video and streams it back via **Pixel Streaming 2 (WebRTC)**.

---

## Prerequisites
*   **Unreal Engine 5.6+** (with C++ support installed).
*   **Visual Studio 2022** (or Rider).
*   **Node.js** (v18 or higher).
*   **SuperCollider** & **TidalCycles**.
*   **Pulsar** Text Editor.
*   A secondary machine running **Daydream Scope** (project currently configured for RunPod).

---

## Step 1: Unreal Engine C++ Setup
*This layer handles the "Nervous System" of the project.*

1.  **Dependencies (`FrostBytes.Build.cs`):**
    Ensure your build file includes the required networking modules:
    ```csharp
    PublicDependencyModuleNames.AddRange(new string[] {
        "Core", "CoreUObject", "Engine", "InputCore",
        "Sockets", "Networking", "OSC", "HTTP", "Json", "JsonUtilities",
        "PixelStreaming", "PixelStreamingPlayer", "WebSockets"
    });
    ```
2.  **Subsystems:**
    Ensure the three core C++ files are in `Source/FrostBytes/Private/Subsystems/` (and headers in `Public`):
    *   `FrostDirectorSubsystem`: Handles OSC listeners, signal smoothing, and prompt construction.
    *   `DaydreamBridgeSubsystem`: Manages the WebSocket connection and JSON payloads.
    *   `CodeDisplaySubsystem`: Handles the UDP listener for the code wall.
3.  **Client Logic:**
    Ensure `DaydreamScopeClient` is present to handle the WebRTC handshake logic via Pixel Streaming 2 delegates.
4.  **Compilation:**
    *   Right-click `FrostBytes.uproject` -> **Generate Visual Studio project files**.
    *   Open the `.sln` and Build Solution (**Ctrl+Shift+B**).
5.  **Plugins:**
    Open UE5, go to **Edit > Plugins**, and enable:
    *   Pixel Streaming
    *   Pixel Streaming Player
    *   OSC

---

## Step 2: The Node.js Bridge
*This layer automatically negotiates the connection with RunPod so UE5 doesn't have to handle complex HTTP/Proxy logic. It could be easily extended to work with a non-RunPod Scope server. It starts immediately on run, so don't start it until you're ready to connect it to a scene.*

1.  **Setup:**
    Navigate to the `/FrostBridge` directory in your terminal:
    ```bash
    npm install
    ```
2.  **Configuration (`.env`):**
    Create a `.env` file in `/FrostBridge` (LoRA/seed parameters optional):
    ```ini
    RUNPOD_URL=https://YOUR-POD-ID-8000.proxy.runpod.net
    RUNPOD_AUTH=YOUR_RUNPOD_API_KEY
    PORT=3000
    ```
3.  **Run:**
    ```bash
    node server.js
    ```
    *Keep this terminal window open.*

---

## Step 3: Audio Configuration
*This layer generates the music and analyzes it for visual data.*

1.  **Startup Script (`startup.scd`):**
    Locate your SuperCollider startup file (File -> Open startup file). Add the custom **Frost Bytes Analysis Engine** block.
    *   *Function:* This creates a synth that listens to `Out.ar(0)`, splits it into 3 bands, calculates Note Density, and broadcasts to `127.0.0.1:7001` (UE5).
2.  **Boot:**
    *   Start SuperCollider.
    *   Press **Ctrl+Shift+L** to recompile the library.
    *   Run `~frost.(true)` to enable data transmission.

---

## Step 4: Pulsar Editor Setup
*This layer sends your raw code text to the 3D wall.*

1.  **Init Script:**
    Open `~/.pulsar/init.js` (or open via File -> Init Script).
2.  **UDP Sender:**
    Add the JavaScript logic that listens for `tidalcycles:eval` events and sends the selected text via UDP to `127.0.0.1:7000`.
3.  **Restart Pulsar** to load the script.

---

## Step 5: Unreal Engine Configuration
*Wiring the C++ logic to the visible world. These are defined in more detail in `UE5/blueprints.md`.*



1. **Materials:**
    *   **`MPC_AudioReact`:** Create a Material Parameter Collection with Scalars for `Bass_Intensity`, `High_Intensity`, etc.
    *   **`M_AuroraSky`:** Ensure it has a `TextureObjectParameter` named `InputTexture`.
2.  **The Brain (`BP_FrostManager`):**
    *   Place this Actor in the level.
    *   **BeginPlay:** Call `DaydreamBridgeSubsystem -> Connect`.
    *   **Timer Loop:** Check `GetVideoTexture`. If valid, update `M_AuroraSky`.
    *   **Event Binding:** Bind `FrostDirector` events (Intensity, Weather) to `MPC_AudioReact`.
3.  **The Screen (`BP_CodeMonitor`):**
    *   Place in level.
    *   Ensure it has the `WBP_CodeTerminal` widget assigned.

---

## Step 6: Launch Sequence (The Performance)

1.  **Scope:** Ensure Scope is running on your secondary machine.
2.  **Node Bridge:** Run `node server.js`. Wait for "Listening on port 3000".
3.  **UE5:** Press **Play** (Standalone Game or packaged build recommended).
    *   *Check:* Status Dot should turn Yellow, then Green.
    *   *Check:* Aurora video should appear on the Sky Plane.
4.  **SuperCollider:** Run `~frost.(true)` to initialize the connection with UE5.
5.  **Pulsar:** Start coding.
    *   *Test:* `d1 $ s "bd"`. Does the wall pulse? Does the code appear on the monitor?

**You are now live.**