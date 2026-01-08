# Frost Bytes Blueprint/Material Setup

This document provides a comprehensive reconstruction guide for the **Unreal Engine 5** portion of the FrostBytes project. It assumes you have the C++ Source Code compiled and the external NodeJS/Tidal/SC scripts configured.

---

### **Phase 1: Global Data Assets**
*Variables that the C++ logic updates and the Materials read*

#### **1. Material Parameter Collection**
*   **Asset Name:** `MPC_AudioReact`
*   **Location:** Content/FrostBytes/Materials/
*   **Scalar Parameters:**
    *   `Bass_Intensity` (Default: 0.0) -> Controls Glow/Subsurface.
    *   `High_Intensity` (Default: 0.0) -> Controls Veins/Glitches.
    *   `Roughness_Mod` (Default: 0.0) -> Controls Gloss/Melting.
    *   `Weather_Density` (Default: 0.0) -> Controls Snow/Fog/Frost Rim.

#### **2. Rich Text Data Table**
*   **Asset Name:** `DT_CodeColors`
*   **Row Type:** `RichTextStyleRow`
*   **Rows:**
    *   `Default`: White Font (Monospace).
    *   `C0`: Cyan Font.
    *   `C1`: Magenta Font.
    *   `C2`: Green Font.
    *   `C3`: Yellow Font.

---

### **Phase 2: Master Materials**

#### **1. M_Frost (Uber Shader for Room)**
*   **Domain:** Surface | **Shading:** Subsurface | **Blend:** Opaque
*   **Graph Logic:**
    *   **Base Color:** `BaseColor_Tint` + (`Fresnel` (Exp 4.0) $\times$ `Weather_Density`).
    *   **Roughness:** Lerp(`Base_Roughness`, `Wet_Roughness`, Alpha=`Roughness_Mod`).
    *   **Emissive:** `Vein_Texture` (Circuit) $\times$ `Vein_Color` $\times$ `High_Intensity` $\times$ `Emissive_Strength`.
    *   **Subsurface Color:** `SSS_DeepColor` $\times$ `Bass_Intensity` $\times$ `SSS_Strength`.

#### **2. M_Frost_Art (Reactive Painting)**
*   **Domain:** Surface | **Shading:** Default Lit | **Blend:** Opaque
*   **Graph Logic:**
    *   **Base Color:** `Art_Texture` (RGB).
    *   **Emissive Logic (Chroma Key):**
        *   Mask 1: Distance(`Art_Texture`, Magenta) < Tolerance $\rightarrow$ Multiply by `Bass_Intensity`.
        *   Mask 2: Distance(`Art_Texture`, Cyan) < Tolerance $\rightarrow$ Multiply by `High_Intensity`.
        *   Mask 3: Distance(`Art_Texture`, Orange) < Tolerance $\rightarrow$ Multiply by `Roughness_Mod`.
        *   **Result:** (Mask1 + Mask2 + Mask3) $\times$ `Glow_Strength`.

#### **3. M_Holo_Circle (Table Visualizer)**
*   **Domain:** Surface | **Shading:** Unlit | **Blend:** Additive
*   **Graph Logic:**
    *   **Coordinates:** Offset UV to Center (0.5). Convert to Polar (Radius/Angle).
    *   **Glitch:** Add `Sine(Angle * 20 + Time) * High_Intensity * 0.1` to Radius.
    *   **Pulse:** Subtract `Bass_Intensity * 0.1` from Target Radius.
    *   **Ring:** `Power(1 - Abs(DistortedRadius - TargetRadius), 50.0)`.
    *   **Focus:** Lerp Power Exponent (50 to 10) based on `Roughness_Mod` (Mids).

#### **4. M_AuroraSky (Video Feed)**
*   **Domain:** Surface | **Shading:** Unlit
*   **Graph Logic:**
    *   **Input:** `TextureObjectParameter` named **`InputTexture`** (Important!).
    *   **Custom Node (Kuwahara):** HLSL smoothing filter inputting the texture object.
    *   **Custom Node (Sharpen):** HLSL sharpen filter inputting the Kuwahara result.
    *   **Output:** Emissive Color.

#### **5. M_AuroraLightFunc (Window Projection)**
*   **Domain:** Light Function
*   **Graph Logic:** `TextureSampleParameter2D` named **`InputTexture`** $\rightarrow$ Emissive Color.

---

### **Phase 3: Scene Objects (Blueprints)**

#### **1. BP_CodeMonitor (The Screen Actor)**
*   **Components:**
    *   `StaticMesh` (Plane/Monitor).
    *   `WidgetComponent` (Class: `WBP_CodeTerminal`, Draw Size: 2160x3840).
    *   `WidgetComponent` "StatusDot" (Class: `WBP_StatusDot`, Draw Size: 32x32).
*   **Functions:**
    *   `UpdateConnectionStatus(Int State)`: Casts to StatusDot widget -> Calls `SetStatus`.

#### **2. WBP_CodeTerminal (The UI)**
*   **Hierarchy:** `SizeBox` -> `ScrollBox` -> `RichTextBlock`.
*   **Logic (`UpdateText` event):**
    1.  **Sanitize:** Replace `<`, `>`, `&`.
    2.  **Color Cycle:** Increment Integer `ColorIndex` % 4.
    3.  **Construct Tag:** Select Node (`<C0>`, `<C1>`...) based on Index.
    4.  **Wrap Lines:** Replace `\n` with `</>\n<Tag>`.
    5.  **Append:** `<Tag>` + Code + `</>`.
    6.  **Store:** Add to String Array `LineHistory`.
    7.  **Render:** Join String Array (Separator: Shift+Enter) -> Set Text.
    8.  **Hush Logic:** If text == "hush", Clear Array and Set MPC Intensities to 0.0.

#### **3. WBP_StatusDot (Connection UI)**
*   **Hierarchy:** `Image` (Brush: Material UI Circle).
*   **Logic (`SetStatus`):**
    *   0: Set Color Red (Error).
    *   1: Set Color Yellow (Connecting).
    *   2: Set Color Green (Ready).
    *   3: Set Color Cyan (Data Sent flash).

#### **4. NS_Snow (Niagara System)**
*   **Emitter:** Fountain template.
*   **Shape:** Box Location (2000x500x50).
*   **User Parameter:** float `SpawnRate`.
*   **Logic:** Emitter Spawn Rate module -> Read from `User.SpawnRate`.

---

### **Phase 4: The Logic Hub (`BP_FrostManager`)**
*This Actor must be placed in the level.*

#### **Event BeginPlay:**
1.  **Initialization:**
    *   Get `BP_CodeMonitor` -> `UpdateConnectionStatus(1)` (Yellow).
    *   Get `UDaydreamBridgeSubsystem` -> **`Connect`**.
    *   Get Sky Plane (Tag: `SkyScreen`) -> Create Dynamic Material Instance -> Save to `SkyDMI`.
2.  **Audio Bindings:**
    *   Get `UFrostDirectorSubsystem`.
    *   Bind `OnIntensityChanged` -> Set MPC `Bass_Intensity`.
    *   Bind `OnHighsChanged` -> Set MPC `High_Intensity`.
    *   Bind `OnAtmosphereChanged` -> Set MPC `Roughness_Mod`.
    *   Bind `OnWeatherChanged` -> Set MPC `Weather_Density` AND Set Niagara Variable `User.SpawnRate` (Map 0-1 to 0-2000).
3.  **Status Bindings:**
    *   Get `UDaydreamBridgeSubsystem`.
    *   Bind `OnDataSent` -> `BP_CodeMonitor` -> `FlashActivity` (Cyan).
    *   Bind `OnBridgeError` -> `BP_CodeMonitor` -> `UpdateConnectionStatus(0)` (Red).
4.  **Start Video Polling:**
    *   Set Timer (1.0s, Looping). Calls custom event `CheckVideo`.

#### **Event CheckVideo (Timer):**
1.  Get `UDaydreamBridgeSubsystem` -> **`GetVideoTexture`**.
2.  Is Valid?
    *   **Yes:**
        *   `SkyDMI` -> Set Texture Parameter (`InputTexture`, Value: VideoTexture).
        *   `BP_CodeMonitor` -> `UpdateConnectionStatus(2)` (Green).
        *   Clear Timer.

#### **Input Actions:**
*   **Key `[`:** `UDaydreamBridgeSubsystem` -> `RestartSession`. Set Status Yellow. Reset Video Timer.
*   **Key `]`:** `UDaydreamBridgeSubsystem` -> `ResetCache`.

---

### **Phase 5: World Setup**

#### **2. Level Actors**
*   **Sky Plane:** Tagged `SkyScreen`. Rotated to face Camera. Scale adjusted to fill window.
*   **Window Light:** RectLight. Source Texture: `M_AuroraLightFunc`.
*   **Snow:** `NS_Snow` placed outside window.
*   **PostProcessVolume:** Manual Exposure (Min/Max 1.0).

#### **3. Build.cs**
*   Added `WebSockets`, `PixelStreaming`, `PixelStreamingPlayer`, `Json`, `Http`.
