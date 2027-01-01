# MVOCAL · Vocal Effect Painter

MVOCAL es un editor de efectos creativos para voces en formato **VST3**, diseñado para insertar en un canal del Mixer de FL Studio. Interfaz oscura propia, pinceles por colores y edición no destructiva sobre la forma de onda. Versión 0.1.1 (beta).

## Cambios de v0.1.1

- Corregida la forma de onda invisible: ahora el componente está registrado, se muestra y recibe gestos.
- Arrastre de WAV directamente sobre la forma de onda; indicadores visuales durante el arrastre.
- Visualización adaptada a la amplitud del clip, sin alterar el volumen del audio.
- Prueba de regresión de la interfaz con archivo WAV sintético, detección del componente y renderizado de la forma de onda.

## Instalación en Mac

1. En GitHub entra a **Actions → Build MVOCAL for macOS**, abre la ejecución más reciente que haya terminado correctamente y descarga el artefacto **MVOCAL-v0.1.1-macOS-universal**. Si no hay ejecución, selecciona **Run workflow → Run workflow**.
2. Descomprime el artefacto y luego el ZIP interior `MVOCAL-v0.1.1-macOS-universal.vst3.zip`. Verás un paquete `MVOCAL.vst3`. No lo abras ni explotes su estructura interna.
3. En Finder pulsa Cmd+Shift+G e introduce `~/Library/Audio/Plug-Ins/VST3`. Crea la carpeta si falta y copia allí `MVOCAL.vst3`. Alternativamente, instala para todos los usuarios en `/Library/Audio/Plug-Ins/VST3` (puede pedir permiso de administrador).
4. Abre FL Studio → **Options → Manage plugins**. Activa **Verify plugins** y pulsa **Find more plugins** (en algunas versiones, Find installed plugins). Comprueba que aparezca MVOCAL como efecto y márcalo como favorito.
5. Abre el Mixer, selecciona la pista de tu voz y carga MVOCAL en un slot de efectos.

Se construye para ambos procesadores (Apple Silicon arm64 e Intel x86_64), destino macOS 11 o posterior. El paquete tiene firma local ad-hoc, no certificado Developer ID ni notarización de Apple: algunos equipos o políticas de macOS podrían impedir cargarlo. No desactives Gatekeeper. Si no aparece, prueba un reescaneo con Verify plugins y Rescan plugins with errors, e informa del error exacto.

## Flujo de trabajo

- Carga el plugin en un insert del Mixer. Pulsa **IMPORT** o arrastra un archivo vocal al editor (WAV, AIFF y otros formatos que reconozca JUCE); también puedes pulsar **CAPTURE**, reproducir la voz en FL Studio y parar la captura con **STOP REC**. Se admite mono/estéreo, 8–192 kHz, hasta 120 s. Empieza por una pista vocal aislada para no capturar otros instrumentos.
- Se analiza la amplitud del audio para dibujar la onda y encontrar bloques de voz separados por silencio. No es reconocimiento de palabras ni afinación automática. Los pequeños trazos inferiores muestran las frases detectadas.
- Elige un efecto de la columna izquierda y arrastra el ratón sobre el intervalo deseado. Haz doble clic en una frase detectada para pintar la frase completa. Puedes superponer zonas; se procesan en el orden de creación.
- Haz clic en una zona para seleccionarla y ajustar MIX y sus dos parámetros. SNAP ajusta los extremos cercanos al inicio/fin de frases. ERASER o clic derecho eliminan zonas. UNDO/REDO recuperan cambios de zonas. ZOOM y SCROLL permiten navegar por clips largos.
- Pulsa PREVIEW para escuchar el resultado desde el plugin. A/B DRY escucha la voz original, A/B WET la versión con efectos. LOOP repite el clip. En FL Studio mantén activo el motor de audio (reproduce una sección sin otra pista sonando si el host suspende el procesamiento en pausa).
- Pulsa **RENDER**. Se genera un WAV de 24 bits a la frecuencia original en `~/Music/MVOCAL Renders` y se habilita **DRAG TO FL**. Arrastra ese botón a la Playlist en FL Studio y colócalo al inicio de la frase original (según el soporte de arrastre externo del host/macOS). **SAVE WAV** guarda una copia donde quieras; si el arrastre no funciona, arrastra el WAV desde Finder a la Playlist o impórtalo desde el navegador de FL Studio.
- Silencia la toma original si vas a reproducir el resultado renderizado. Guarda el WAV dentro de la carpeta de tu proyecto para no perder sus referencias.

El VST3 no tiene acceso directo a la Playlist ni puede crear clips en una posición de compás mediante una API estándar. El audio de entrada pasa sin modificar durante la captura; los efectos pintados se aplican mediante render offline y preview, no en modo inserto sincronizado a la línea temporal del host. El estado del plugin conserva la voz y las zonas dentro del proyecto FLP; puede aumentar el tamaño del proyecto.

## Pinceles

| Efecto | Parámetro A | Parámetro B |
|---|---|---|
| Reverb | Decay (s) | Damping (%) |
| Delay | Tiempo (ms) | Feedback (%) |
| Reverse reverb | Rise (ms) | Darkness (%) |
| Stutter | Slice (ms) | Gate (%) |
| Doubler | Spread (ms) | Detune (cents) |
| Phone | Low cut (Hz) | High cut (Hz) |
| Pitch | Shift (semitonos) | Grain (ms) |

Todos incluyen un control MIX. Reverb/delay añaden colas, manteniendo el alineamiento y extendiendo el WAV si es preciso. Reverse crea una entrada antes de la zona (limitada por el comienzo del archivo). Stutter repite el inicio de la zona en su duración. Doubler convierte mono a estéreo. Pitch utiliza granulación solapada y conserva la duración; no preserva formantes ni detecta notas, por lo que puede añadir coloración. Los tiempos se ajustan en ms/s, no están sincronizados al BPM por el momento.

## Compilación local (opcional)

Necesitas Xcode con command line tools, CMake >= 3.22 y conexión a GitHub.
```bash
git clone https://github.com/MoisesMM19/MVOCAL.git
cd MVOCAL
cmake -S . -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build --config Release --target MVOCAL_VST3
```
El resultado queda en `build/MVOCAL_artefacts/Release/VST3/MVOCAL.vst3`. El workflow automatiza las pruebas, construcción y empaquetado.

## Pruebas

```bash
cmake -S . -B engine-build -DMVOCAL_ENGINE_ONLY=ON
cmake --build engine-build
ctest --test-dir engine-build --output-on-failure
```

Las pruebas portables comprueban cada efecto, la detección de frases, el passthrough sin zonas, colas, reverse y estéreo. La compatibilidad final del VST3, calidad auditiva, estabilidad en proyectos largos y el arrastre externo requieren pruebas en FL Studio para macOS. El código usa JUCE 8.0.6 obtenido de su repositorio oficial; respeta sus términos de licencia y obtén una licencia apropiada antes de distribuir un producto comercial. Este repo no incluye grabaciones vocales ni recursos de terceros.

Documentación: [Image-Line: Plugin Manager](https://www.image-line.com/fl-studio-learning-content/fl-studio-online-manual/html/envsettings_files.htm) · [JUCE](https://juce.com/) · [JUCE licensing](https://juce.com/get-juce/).
