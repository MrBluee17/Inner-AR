# Inner AR — Inner Instruments

Plugin instrument VST3 / Standalone basado en JUCE 8.

## Esta versión corregida

- Incluye un motor de síntesis integrado para los nueve instrumentos; no necesita WAV externos para producir sonido.
- Permite seleccionar los nueve instrumentos desde la lista lateral.
- Corrige la lectura del parámetro `AudioParameterChoice`: JUCE almacena su valor normalizado (0..1), por lo que se convierte al índice real 0..8 antes de seleccionar el sintetizador.
- Mantiene el teclado virtual y la entrada MIDI desde el DAW.
- Los controles inferiores de Dynamics, Reverb, Delay, Tone, Brightness, Resonance, Space y Expression están vinculados a parámetros del plugin.
- Permite cargar un WAV opcional por instrumento. El sonido sintetizado integrado permanece disponible.
- Guarda los parámetros y las rutas de muestras en el estado del proyecto.

## Compilar en Windows

Requisitos:
- Visual Studio 2022 con el workload **Desktop development with C++**.
- CMake 3.22 o superior.
- Conexión a Internet la primera vez, porque CMake descarga JUCE 8.0.4.

Desde la carpeta del proyecto:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

El plugin VST3 normalmente queda en:

```text
build/InnerAR_artefacts/Release/VST3/Inner AR.vst3
```

Copia la carpeta `.vst3` a:

```text
C:\Program Files\Common Files\VST3
```

Después abre REAPER y ejecuta **Options > Preferences > Plug-ins > VST > Re-scan**.

## Nota honesta sobre el sonido

La síntesis integrada es una recreación algorítmica inicial: los instrumentos tienen familias tímbricas distintas (cuerdas pulsadas, percusión y vientos), pero todavía no equivale a una librería de instrumentos acústicos muestreados profesional. La siguiente etapa debe refinar cada modelo, las articulaciones y los controles específicos.
