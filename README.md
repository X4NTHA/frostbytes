
***

# Frost Bytes

**A Synesthetic Virtual Production Environment for Live Coding & Generative AI**

"Frost Bytes" is an immersive Unreal Engine 5 live virtual production performance platform where code, audio, and generative video converge in real-time. Designed for the virtual artist **X4NTHA**, this project transforms a live-coded TidalCycles set into a reactive visual experience.

The environment breathes with the music: bass frequencies drive subsurface scattering, high-frequency glitches trigger emissive circuit veins, and the density of the code dictates the weather intensity. Outside the window, a custom-trained AI model generates an infinite, morphing Aurora Borealis that reacts cinematically to the subject matter of the code being written.

## System Architecture

This project utilizes a custom, low-latency pipeline to bridge local audio physics with cloud-based generative video.

*   **Audio Core:** **TidalCycles** & **SuperCollider** analyze frequency bands (Bass/Mids/Highs) and note density in real-time, broadcasting OSC data to the game engine.
*   **The Brain:** Custom **C++ Subsystems** within UE5 (FrostDirector) smooth erratic audio data into organic curves and manage the prompt generation logic.
*   **The Bridge:** A local **Node.js** signaling server manages the connection to **Daydream Scope** (running on RunPod), handling authentication and WebRTC negotiation.
*   **The Visuals:** **Unreal Engine 5.6** renders the scene using Lumen, displaying the live code and visualizers on in-world monitors and mapping the returning AI video stream to the environment via Pixel Streaming 2.

## Repository Structure

This repository contains the source code for the Unreal Engine 5.6 C++ subsystems and the external bridge infrastructure.

**`/Source`**:
*   **`/UE5`**: Custom C++ Subsystems (`FrostDirector`, `DaydreamBridge`, `CodeDisplay`). Blueprints write-up.
*   **`/FrostBridge`**: The Node.js WebSocket/HTTP bridge for communications between the UE5 C++ code and RunPod.
*   **`/Tidal`**: Pulsar init script (`init.js`) and SuperCollider startup configuration (`startup.scd`).

## Getting Started

Due to the complexity of the infrastructure required, setup instructions are broken down by component. A high-level

## License

This project's source code is licensed under the MIT License.

All creative assets are licensed under the **Creative Commons Attribution 4.0 International (CC BY 4.0)**.

---

*Created as part of the Daydream AI Video Program - Scope track.*