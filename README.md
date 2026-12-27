# ORD CLIP GAIN 1.0

Detecta, corta y elimina silencios en voces. VST3 (y aplicación independiente en Windows), C++17 + JUCE 8.

## Limitación del formato VST3
Un VST3 solo recibe y devuelve audio: **no puede cortar, mover ni borrar clips del arreglo del DAW**
(ARA2 tampoco lo permite). Por eso el plugin trabaja así:

1. Obtiene el audio: lo arrastras al plugin (WAV, AIFF, FLAC), o pulsas Play en el DAW y al detener se analiza.
2. Ajustas el nivel y revisas las zonas rojas.
3. **CORTAR Y ELIMINAR** genera un WAV nuevo (32 bit float) en `Documentos/ORD CLIP GAIN`.
4. Arrastras la forma de onda a tu pista. El original no se modifica.

La captura en tiempo real tarda lo que dura el audio; arrastrar el archivo es inmediato.
La exportación offline del DAW no se captura.

**Voces sobre una pista musical:** al unir los fragmentos, la voz queda más corta y se desincroniza.
Activa en ⚙ **Mantener sincronía** para silenciar los espacios sin cambiar la duración.

## Compilar en Windows 10/11
- **En tu PC:** instala Visual Studio 2022 (C++ de escritorio), CMake y Git; ejecuta `COMPILAR_WINDOWS.bat`.
  La primera vez descarga JUCE.
- **Sin instalar nada:** sube esta carpeta a un repositorio de GitHub; en la pestaña *Actions* se compila sola
  y puedes descargar el resultado (*Artifacts*).

Instalación: copia `ORD CLIP GAIN.vst3` a `C:\Program Files\Common Files\VST3` y reescanea plugins.

## Ajustes (⚙)
| Control | Por defecto | Qué hace |
|---|---|---|
| Pre-roll / Post-roll | 60 / 120 ms | Margen antes y después de la voz. En modo Actividad amplían el corte |
| Silencio mínimo | 250 ms | Pausas más cortas no se cortan |
| Fade in / out | 5 / 10 ms | Solo en los bordes de corte |
| Medidor | RMS (ventana 10 ms) | O Peak |
| Mantener sincronía | No | Silencia sin acortar |

También: cargar, guardar como, capturar de nuevo, deshacer (8 niveles) y reset.

## Notas
- Máximo 30 minutos, mono o estéreo. Todo el audio se mantiene en memoria.
- Los resultados capturados incluyen marca de tiempo BWF, útil para “mover a posición original” en DAW que la admiten.
- Los botones − y × de la cabecera son decorativos (atenuados): la ventana la controla el DAW.
- La escala en dB junto a la onda reproduce el diseño y es orientativa; la onda se ajusta al pico del audio.
- Al reabrir un proyecto se recarga el último WAV desde disco (el historial de deshacer no se guarda).

## Estado de verificación
Verificado **en Linux**: pruebas del motor, prueba de extremo a extremo y pluginval (nivel 8).
**Pendiente:** compilar en Windows y probar en Ableton Live, FL Studio, Studio One, Cubase y Reaper.

## Estructura
`Source/Core/ClipEngine.h` motor (sin JUCE) · `Source/PluginProcessor.*` captura, archivos y deshacer ·
`Source/PluginEditor.*` interfaz · `Tests/` · `Assets/` logos (de tu diseño) y fuente Montserrat (licencia OFL).

## Licencia de JUCE
JUCE 8 se usa bajo AGPLv3 o bajo licencia comercial de JUCE. Si vas a distribuir el plugin sin publicar
el código, revisa las condiciones en https://juce.com/get-juce/
