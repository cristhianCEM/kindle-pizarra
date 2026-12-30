# Kindle Pizarra — Portrait E-Ink Edition

Aplicación nativa de **bocetos, esquemas y diagramas rápidos** en **C (C11)** para dispositivos **Kindle** con jailbreak moderno (**firmware ≥ 5.16.3**, `armhf` hard-float, compatible con Scriptlets / Universal Hotfix / Jobman / kTerm).

Reutiliza la arquitectura portrait vectorial e-ink compartida (`sk_*`, `FBInk`, fuente **Roboto** embebida con `stb_truetype`, panel rápido `sk_quick` con botón `SK_ICON_GEAR`, fix de refrescos `DU`/`DU4` en MTK y compilación estática con `zig cc`).

---

## Características principales (`v1.0.0`)

- **Capa de tinta separada del fondo (plantillas no destructivas):**
  - El borrador elimina solo tus trazos y deja intacta la plantilla debajo.
  - 4 plantillas intercambiables en cualquier momento: **Blanco**, **Cuadrícula (`Cuadr.`)**, **Punteado (`Puntos`)** y **Renglones (`Rengl.`)**.
- **Herramientas táctiles pensadas para e-ink:**
  - **Pluma** (interpolación continua por cápsula sin puntos sueltos al trazar rápido).
  - **Borrador** (radio ampliado para mayor comodidad con el dedo).
  - **Línea**, **Rectángulo (`Rect.`)** y **Círculo** con vista previa en vivo sin mutar el lienzo hasta soltar, y trazos discretos herméticos.
  - **Relleno (`Relleno`)** por *scanline flood fill* iterativo (sin recursión).
  - **4 grosores** escalados automáticamente a la resolución de pantalla y **4 tonos de gris** (`Negro`, `Oscuro`, `Medio`, `Suave`).
- **Deshacer / Rehacer eficiente:**
  - Pila de parches dispersos (*diff spans*) sin pérdida de hasta **24 pasos** (presupuesto máximo de 8 MB en RAM), incluyendo la acción **Limpiar lienzo**.
- **Modos de refresco e-ink:**
  - **`Híb.` (por defecto):** refresco parcial rápido `DU` al arrastrar y pulido `GL16` al soltar tonos grises, formas o rellenos.
  - **`DU`:** blanco y negro rápido con trama Bayer `4×4` (máxima respuesta).
  - **`GL16`:** 16 niveles de gris suaves (*aspecto papel*).
- **Tema Claro / Oscuro (modo pizarra):**
  - Accesible desde el panel **Configuración Rápida Kindle (`sk_quick`)** con el botón de engranaje (`SK_ICON_GEAR`) o deslizando hacia abajo desde la barra superior (no interfiere al dibujar cerca del borde superior del lienzo).
  - En modo **Oscuro**, el lienzo se invierte como una pizarra negra con tiza blanca y gris.
- **Guardado atómico, galería y exportación a PNG:**
  - Formato nativo compacto **`.pzr`** (cabecera `PZR1` con CRC-32 + compresión PackBits RLE y escritura atómica `.tmp` + `rename`).
  - **Galería** paginada (`2×3`) con miniaturas proporcionales para abrir, crear o borrar bocetos (con confirmación).
  - **Exportación a PNG** en C puro (sin dependencias externas, escala de grises de 8 bits) directo en **`/mnt/us/pizarras/`** para sacar tus dibujos por USB o SSH.
  - Preferencias persistentes en `/mnt/us/games/kindle-pizarra/.kindle_pizarra_save`.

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
   Los bocetos guardados (`.pzr`) y las imágenes exportadas (`.png`) se almacenan en `/mnt/us/pizarras/` (fallback `/mnt/us/games/kindle-pizarra/pizarras/` o `/tmp/pizarras/`).

---

## Compilación y pruebas en PC

```powershell
# Compilar binario headless para PC
python build.py host

# Pruebas unitarias (155 checks) + 13 previsualizaciones PNG
python build.py test

# Solo binario estático ARMv7hf para Kindle
python build.py kindle

# Generar portada/ícono y empaquetar dist/ (incluye licencias y disclaimer)
python build.py package

# Release completa (tests + package + build/releases/kindle-pizarra-v1.0.0.zip)
python build.py release
```

---

## Licencia, IA y exención de responsabilidad

- **Licencia:** distribuido bajo **[GNU GPL-3.0-or-later](LICENSE)** (enlazado estáticamente con `FBInk`). La fuente **Roboto** está bajo **[Apache-2.0](assets/fonts/LICENSE-Apache-2.0.txt)** (ver [NOTICE.txt](assets/fonts/NOTICE.txt)).
- **Uso de IA:** este proyecto fue generado y documentado con asistencia de **Inteligencia Artificial (IA)**.
- **Obra original:** código, portada e interfaz creados desde cero sin recursos ni marcas de aplicaciones comerciales.
- **Sin garantía / uso bajo tu propio riesgo:** se entrega **"tal cual" (*AS IS*)**, sin garantías ni responsabilidad por daños, pérdida de datos o fallos en el dispositivo. Lee el aviso completo en [DISCLAIMER.md](DISCLAIMER.md).
- **Marcas registradas:** proyecto independiente sin afiliación ni respaldo de Amazon ni de Microsoft. *Kindle* es una marca registrada de Amazon.com, Inc.
