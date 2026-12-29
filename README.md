# ShakeBreaker (VST3 para FL Studio)

Cadena de señal: EQ Pre > Pre-Distorsión (Clip Color / Tube / Diode / Fold) > EQ 1 (M/S) > Waveshaper > EQ 2 (M/S) > Distorsión final (Warm / Fuzz / Destroy) > Color (Tilt, Exciter, Bitcrush, Downsample) > Mix/Out.

Cada EQ tiene 6 bandas (low shelf, 4 peak, high shelf) y cada banda puede procesar Stereo, Mid o Side.

## Instalar (Windows)
1. Instala Visual Studio (Community) con "Desarrollo para escritorio con C++", CMake y Git.
2. Clic derecho en `install_windows.bat` > Ejecutar como administrador.
3. FL Studio: Options > Manage plugins > Find installed plugins.

## macOS
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --target ShakeBreaker_VST3
Copia el .vst3 de build/ShakeBreaker_artefacts/Release/VST3 a ~/Library/Audio/Plug-Ins/VST3

Se descarga JUCE 8 automáticamente (licencia JUCE: gratis personal/AGPL; revisa sus términos si lo distribuyes).

## Sin instalar Visual Studio (compilar en la nube)
1. Sube esta carpeta a un repositorio de GitHub (gratis).
2. Pestaña Actions > "Build ShakeBreaker (Windows)" > Run workflow.
3. Descarga el artefacto `ShakeBreaker-Windows` (contiene `ShakeBreaker.vst3` e `Instalar.bat`).
4. Descomprime y ejecuta `Instalar.bat` como administrador.
