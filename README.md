# Orchid

**Manual con imágenes: https://rogerbacardit.github.io/movy-orchid/**

Módulo **MIDI FX** para [Movy](https://github.com/rogerbacardit/movy-brain) en el Ableton Move (Schwung). Es un motor de acordes: los pads de la izquierda son un teclado de escala, los de la derecha son botones de acorde y conmutadores, y los knobs controlan voicing, modo de interpretación (strum, slop, arp, pattern), bajo y FX por CC.

El nombre visible es **Orchid** (antes ChordGen). El id del módulo, la carpeta y el `dsp.so` siguen siendo `chordgen`, así que las instalaciones existentes (`modules/midi_fx/chordgen`) siguen funcionando.

![Orchid sobre el Ableton Move](docs/img/layout-pads.png)

*Vista cenital del Move: pads y los 8 encoders son lo único que usa Orchid; el resto de controles (en gris) no se leen. Ilustración generada, proporciones tomadas de la foto de producto de Ableton.*

## Requisitos

* Ableton Move con Schwung y Movy.
* Movy con **`ui-module-leds-v14.js`** (rama `module-leds`, commit `22279ed1`), que permite que `midi_fx1` controle los pads y sus LEDs. Sin esa versión el módulo suena igual pero sin pads iluminados ni texto de estado.
* Para compilar: `make` y un compilador C; para el ARM, `aarch64-linux-gnu-gcc` o Docker.

## Pads

4 filas x 8 columnas (fila 1 = abajo), dos mitades de 4x4. Las notas MIDI van de 36 (abajo a la izquierda) a 67.

**Izquierda, columnas 1-4: teclado de escala.** Grado = (fila-1)*4 + columna; abajo a la izquierda es la tónica (2 octavas y pico de la escala elegida). Sin ningún pad de acorde pulsado toca notas sueltas; con un pad de acorde pulsado, la nota pulsada es la raíz del acorde.

**Derecha, columnas 5-8: acordes** (mantener = momentáneo, sin latch; manda el último pulsado):

| fila | col 5 | col 6 | col 7 | col 8 |
|------|-------|-------|-------|-------|
| 4 (arriba) | Maj 0,4,7 | Min 0,3,7 | Sus2 0,2,7 | Sus4 0,5,7 |
| 3 | 7 0,4,7,10 | Maj7 0,4,7,11 | m7 0,3,7,10 | mMaj7 0,3,7,11 |
| 2 | Dim 0,3,6 | m7b5 0,3,6,10 | Aug 0,4,8 | Dim7 0,3,6,9 |
| 1 (abajo) | Inversión (cicla 0-3) | Strum on/off | Arp on/off | Bass Drop (off / -1 / -2 oct) |

Los pads Strum y Arp fijan el modo Perform (K2): se iluminan cuando ese modo está activo y al pulsarlos de nuevo vuelve a Off. Cambiar acorde, voicing o bajo con teclas mantenidas **revoicea en el sitio** (las notas compartidas siguen sonando).

Colores de LED: tónica en azul, grados en gris; acordes en amarillo (tríadas), cian (séptimas) y rosa (dim/aug), más brillantes al pulsarlos; tecla activa en blanco; toggles en verde (Strum/Arp) y morado (Bass Drop) cuando están activos. Los colores de la imagen son aproximados.

## Knobs

![Mapa de knobs](docs/img/knob-map.png)

| Knob | Parámetro | Valores |
|------|-----------|---------|
| K1 | voicing | root, inv1, inv2, open, drop2, spread |
| K2 | mode | off (bloque), strum, slop (offsets aleatorios 0-20 ms, +-12 de velocity), arp (ascendente), pattern (ritmo fijo de 8 pasos: x.xx.xx.) |
| K3 | rate | 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32, 1/32T (Arp/Pattern) |
| K4 | ctx | Strum/Slop: retardo 5-150 ms entre notas; Arp/Pattern: gate 5-100% |
| K5 | bass | off, unison (raíz pulsada a su altura), -1 oct, -2 oct (voz extra) |
| K6 | fx_type | reverb CC91, chorus CC93, delay CC94, phaser CC95, drive CC77 |
| K7 | fx_amount | 0-100% a CC 0-127, suavizado, máx. 30 CC/s; el tipo anterior vuelve a 0 |
| K8 | detune | 0-25 cents. **Solo parámetro, no implementado** (ver límites) |

Parámetros solo de menú: `octave` (-3..3), `root` (C..B), `scale` (major, minor, dorian, mixolydian, harm minor), `bpm` (40-240, se usa si no hay MIDI clock), `inv_cycle`, `vel_tilt`, `bass_drop`.

## Pantalla

El módulo no dibuja la pantalla: expone `status_text` y el host (Movy) lo muestra. Muestra el nombre del acorde (p. ej. `Cm7 /1`) al pulsar una tecla y `Nombre: valor` al mover un knob.

![Textos de estado](docs/img/status-screen.png)

*Las imágenes de este repositorio son ilustraciones generadas desde el código, no capturas del dispositivo.*

## Tempo

Arp y Pattern usan el tempo del MIDI clock entrante (0xF8, 24 PPQN, promediado por beat) si el host lo reenvía; si no, el parámetro `bpm`.

## Instalación

    make arm        # genera build/chordgen-module.tar.gz
    tar -xzf build/chordgen-module.tar.gz
    scp -r chordgen ableton@move.local:/data/UserData/schwung/modules/midi_fx/

Después, carga Orchid como MIDI FX 1 de una pista de Movy.

## Límites de la API de módulos

* El host no expone escala/tónica ni tempo a los MIDI FX: escala y tónica son parámetros del módulo.
* Detune: un MIDI FX solo puede enviar pitch bend de canal (mueve todas las notas) y no tiene canales por voz, así que K8 se guarda pero no emite nada.
* Notas colgadas: cada note-on se cuenta por (canal, nota). Se envían note-off al soltar el pad, al cambiar modo/acorde/voicing, con MIDI stop (0xFC), CC123/CC120 y el parámetro `panic`. `destroy_instance` no tiene buffer de salida, así que al descargar el módulo el host debe enviar all-notes-off.
* Máximo 16 mensajes por llamada; el resto espera en una cola de 1024 eventos.

## Compilar y probar

    make test                            # build de host + test/smoke.c
    make arm                             # cross-compila para el Move
    python3 scripts/gen-module-json.py   # regenera module.json

Versión actual: 0.3.0.
