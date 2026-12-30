# Kindle Pizarra — Portrait E-Ink Edition

Aplicación nativa de **bocetos, esquemas y diagramas rápidos** en **C (C11)** para dispositivos **Kindle** con jailbreak moderno (**firmware ≥ 5.16.3**, `armhf` hard-float, compatible con Scriptlets / Universal Hotfix / Jobman / kTerm).

Reutiliza la arquitectura portrait vectorial e-ink compartida (`sk_*`, `FBInk`, fuente **Roboto** embebida con `stb_truetype`, panel rápido `sk_quick` con botón `SK_ICON_GEAR`, fix de refrescos `DU`/`DU4` en MTK y compilación estática con `zig cc`).

---

## Características principales (`v1.1.0`)

- **Lienzo máximo (~84 % de la altura de pantalla):**
  - Una sola barra inferior compacta y una cabecera delgada dejan la mayor parte de la pantalla libre para dibujar.
  - Los controles secundarios se agrupan en **modales/popovers** limpios (`Formas`, `Trazo` y `Opciones`) en lugar de filas llenas de botones repetitivos.
- **Capa de tinta separada del fondo (plantillas no destructivas):**
  - El borrador elimina solo tus trazos y deja intacta la plantilla debajo.
  - 4 plantillas seleccionables desde **`OPC.`**: **Blanco**, **Cuadrícula (`Cuadr.`)**, **Punteado (`Puntos`)** y **Renglones (`Rengl.`)**.
- **Herramientas táctiles pensadas para e-ink:**
  - **Pluma** (interpolación continua por cápsula).
  - **Aerógrafo (`Aeróg.`)** con rocío punteado suave ideal para sombreado en tinta electrónica.
  - **Borrador (`Borr.`)** con tamaño ampliado y vista de aros huecos en el selector de grosor.
  - **Relleno (`Rell.`)** por *scanline flood fill* iterativo (sin recursión).
  - **Formas (`Formas ▾`)** — modal `4 × 2` con **8 formas básicas**:
    - **Línea**, **Flecha**, **Rectángulo**, **Círculo**, **Triángulo**, **Rombo**, **Nube** y **Estrella**.
    - **Tipo de línea:** **Sólida**, **Rayas** (discontinua) y **Puntos** (punteada).
    - **Tipo de relleno** (formas cerradas): **Sin**, **Sólido** (borde oscuro automático sobre tonos grises) y **Trama** (achurado diagonal).
    - Vista previa en vivo no destructiva antes de soltar el dedo.
  - **Trazo y tono (`Trazo ▾`)** — panel desplegable con 4 grosores (`Fino`, `Medio`, `Grueso`, `Ancho`), 4 tonos (`Negro`, `Oscuro`, `Medio`, `Suave`) y acceso rápido al tipo de línea.
- **Deshacer / Rehacer eficiente:**
  - Pila de parches dispersos (*diff spans*) sin pérdida de hasta **24 pasos** (presupuesto máximo de 8 MB en RAM), incluyendo **Limpiar lienzo**.
- **Opciones (`OPC.`) y refresco e-ink:**
  - **Plantillas**, estilo de refresco (**`Híbrido`**, **`DU (B/N)`**, **`GL16`**), **Exportar PNG**, **Limpiar `GC16`** y acceso directo a **Config. Rápida Kindle (`sk_quick`)**.
  - En modo **`Híbrido`**, arrastra con `DU` rápido y pule toda el área `drag_dirty` con `GL16` al soltar para evitar parches moteados sobre plantillas o grises.
- **Tema Claro / Oscuro (modo pizarra):**
  - Accesible desde **`⚙` (`SK_ICON_GEAR`)** o deslizando desde la barra superior (no interfiere al dibujar cerca del borde superior).
  - En modo **Oscuro**, el lienzo se invierte como una pizarra negra con tiza blanca y gris.
- **Guardado atómico, galería y exportación a PNG:**
  - Formato nativo compacto **`.pzr`** (cabecera `PZR1` con CRC-32 + compresión PackBits RLE y escritura atómica).
  - **Galería** paginada (`2×3`, hasta 256 documentos) con miniaturas proporcionales.
  - **Exportación a PNG** en C puro (8-bit escala de grises, Adler-32 por bloques) en **`/mnt/us/pizarras/`**.
  - Preferencias persistentes v2 en `/mnt/us/games/kindle-pizarra/.kindle_pizarra_save` (compatible con archivos v1).

---

## Instalación en tu Kindle

1. Compila y empaqueta:
   ```powershell
   python build.py package
   ```
2. Copia el contenido de `dist/` a `/mnt/us/`:
   - `dist/documents/Pizarra.sh` → `/mnt/us/documents/Pizarra.sh`
   - `dist/games/kindle-pizarra/` → `/mnt/us/games/kindle-pizarra/`
3. Ábrelo desde la **Biblioteca** (tocando **Pizarra**) o desde **kTerm**:
   ```sh
   sh /mnt/us/games/kindle-pizarra/kterm_run.sh
   ```

---

## Compilación y pruebas en PC

```powershell
python build.py test      # Pruebas unitarias + 13 previsualizaciones PNG
python build.py kindle    # Binario estático ARMv7hf para Kindle
python build.py package   # Portada/ícono + dist/ (con licencias y disclaimer)
python build.py release   # Tests + package + build/releases/kindle-pizarra-v1.1.0.zip
```

---

## Licencia, IA y exención de responsabilidad

- **Licencia:** distribuido bajo **[GNU GPL-3.0-or-later](LICENSE)** (enlazado estáticamente con `FBInk`). La fuente **Roboto** está bajo **[Apache-2.0](assets/fonts/LICENSE-Apache-2.0.txt)** (ver [NOTICE.txt](assets/fonts/NOTICE.txt)).
- **Uso de IA:** este proyecto fue generado y documentado con asistencia de **Inteligencia Artificial (IA)**.
- **Obra original:** código, portada e interfaz creados desde cero sin recursos ni marcas de aplicaciones comerciales.
- **Sin garantía / uso bajo tu propio riesgo:** se entrega **"tal cual" (*AS IS*)**, sin garantías ni responsabilidad por daños, pérdida de datos o fallos en el dispositivo. Lee el aviso completo en [DISCLAIMER.md](DISCLAIMER.md).
- **Marcas registradas:** proyecto independiente sin afiliación ni respaldo de Amazon ni de Microsoft. *Kindle* es una marca registrada de Amazon.com, Inc.
