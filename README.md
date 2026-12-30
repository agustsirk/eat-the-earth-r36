# Eat the Earth — Cake Planet (Native C + SDL2 para R36 Ultra / RK3326)

Reimplementación nativa en **C + SDL2 puro** (sin dependencias externas, motor voxel 3D deformable multihilo a 4 núcleos para Cortex-A35, audio procedural y fuente integrada) diseñada especialmente para la pantalla cuadrada **720×720** y controles de doble stick de la **R36 Ultra** (y compatible con R36S / consolas RK3326 con ArkOS, EmuELEC, AmberELEC, ROCKNIX o Batocera).

## Qué incluye
- **Mundo 3D deformable real** (voxel cake): al morder cualquier objeto (como el auto rojo del vecino en *Sycamore Lane*), se excava en 3D revelando capas de bizcocho + betún por dentro.
- **5 Escalas progresivas**:
  1. *Sycamore Lane* (Auto Red Velvet, mesa de cumpleaños Funfetti, árboles Matcha, casas)
  2. *Sweetville* (Rascacielos Tiramisú, autobús Lemon Curd, puente de Caramelo)
  3. *Pacific Coast* (Océano Pacífico de Blueberry Jelly, playa Mango Sorbet, volcán Molten Ganache)
  4. *Continental Crust* (Continentes Napolitanos y polos Mint Chip)
  5. *Planet Earth (Space)* (Vuelo libre 3D en el espacio comiéndote el planeta Tierra esférico completo hasta el núcleo de chocolate fundido)
- **15 Utensilios desbloqueables** (de *Dessert Fork* y *Butter Knife* hasta *Orbital Spoon* y *Golden Fork*).
- **20 Sabores de pastel** registrables en el *Flavor Book*.
- **5 Mejoras corporales** (*Jaw Size, Wrist Speed, Arm Reach, Sweet Palate, Super Grip*).
- **Modo velocidad 1x / 4x / 10x** en el menú de pausa + guardado automático/manual (`save.dat`).

## Controles en R36 Ultra
| Botón | Acción |
|---|---|
| **Stick Izquierdo / D-Pad** | Caminar / Volar (en el espacio) |
| **Stick Derecho** | Mirar alrededor (cámara 3D) |
| **A / R2** (mantener) | Comer / Excavar pastel |
| **B** | Saltar / Subir en el espacio |
| **L2** | Correr / Turbo |
| **L1 / R1** | Cambiar utensilio rápido |
| **X** | Menú de Mejoras (*Upgrades*) |
| **Y** | Libro de Sabores (*Flavor Book*) |
| **Select** | Menú de 15 Utensilios |
| **Start** | Pausa / Cambiar Escala / Velocidad 1x-4x-10x / Guardar |
| **Select + Start** | Guardar y salir rápido (estándar PortMaster) |

## Instalación en R36 Ultra
1. Conecta la tarjeta microSD de tu R36 Ultra a tu PC.
2. Copia `Eat the Earth.sh` y la carpeta `eattheearth/` (de `dist/ports/` o del ZIP `eattheearth-r36ultra-portmaster.zip`) dentro de la carpeta `ports/` de tu SD:
   - **ArkOS / AmberELEC**: `/roms/ports/` (o `/roms2/ports/` si usas doble SD)
   - **EmuELEC / ROCKNIX**: `/storage/roms/ports/` o `/roms/ports/`
   - **Batocera / Knulli**: `/userdata/roms/ports/`
3. Reinicia EmulationStation / refresca la lista de juegos y abre **Ports → Eat the Earth**.

## Mejoras Gráficas v2 (100% CPU + SDL2, sin OpenGL)
- **Primer crecimiento (*Sycamore Lane*) en alta calidad**: auto Red Velvet con parachoques, parrilla, espejos, faros luminosos y rines; pastel de cumpleaños de 2 pisos con velas, cerca blanca, flores, paso peatonal, faroles y casas con chimenea y tejas.
- **Texturas procedurales sub-voxel (UV)**: capas de betún ondulado y bizcocho poroso al morder, brillo automotriz, reflejo en ventanas, tablones en casas, tejas y olas animadas en el Océano Pacífico.
- **Sombras solares reales + Oclusión Ambiental (AO)**: profundidad 3D real dentro de cada mordida y sombras proyectadas en la calle.
- **Etapa final (*Planet Earth*) intacta y probada**: mantiene el rendimiento fluido original.
- **Menú de Pausa experimental**: cambia en vivo `3D QUALITY (180P / 240P HD / 360P ULTRA)`, `SHADOWS + AO (ON/OFF)` y `FPS COUNTER` para ver cómo cada técnica afecta los FPS en tu R36 Ultra.

## Guía rápida para aprender juntos en el código
- **`src/world.c`** (`build_red_car`, `generate_stage_sycamore`): construye objetos 3D usando cajas (`fill_box`) y esferas (`fill_sphere`). ¡Prueba cambiar colores o añadir un segundo auto!
- **`src/renderer.c`** (`sample_surface_color`, `compute_edge_ao`, `render_scanlines`): tiene comentarios en español explicando raycasting DDA, coordenadas UV, sombras del sol y oclusión ambiental.

## Compilar desde código fuente
- **PC Linux (x86_64)**: `make && ./eattheearth`
- **ARM64 (RK3326 / R36 Ultra)**: `make aarch64 && make package` (Debian Bullseye `GLIBC_2.17`, `-O3 -mcpu=cortex-a35`, enlazado solo a `libSDL2`, `libm`, `libpthread` y `libc`).
