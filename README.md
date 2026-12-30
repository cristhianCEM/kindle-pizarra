# Kindle Pizarra — Portrait E-Ink Edition

Aplicación nativa de **bocetos y diagramas rápidos** en **C (C11)** para dispositivos **Kindle** con jailbreak moderno (**firmware ≥ 5.16.3**, `armhf` hard-float, compatible con Scriptlets / Universal Hotfix / Jobman / kTerm).

Reutiliza la arquitectura portrait vectorial e-ink compartida (`sk_*`, `FBInk`, fuente **Roboto** embebida con `stb_truetype`, panel rápido `sk_quick` con botón `SK_ICON_GEAR`, fix de refrescos `DU`/`DU4` en MTK y compilación estática con `zig cc`).

---

## Estado actual (`v0.1.0` — repositorio inicial)

Esqueleto base compilable y listo para implementar el motor de dibujo:

- Capa de plataforma `sk_platform_*` (framebuffer + multitouch + LIPC + guardado en `/mnt/us/games/kindle-pizarra`).
- Renderizador vectorial `sk_gfx` con soporte UTF-8 y fuente Roboto embebida.
- Panel de **Configuración Rápida Kindle** (`sk_quick`) accesible desde el botón de engranaje (`SK_ICON_GEAR`) o deslizando desde el borde superior.
- Portada `kindle/icon.png` y lanzadores `kindle/Pizarra.sh` / `kindle/kterm_run.sh`.
- Script unificado `build.py` (tests, preview PNG, cross-compilación Zig ARMv7hf, empaquetado con avisos legales y `.zip` de release).

### Próximos pasos previstos
- Lienzo de dibujo con interpolación de trazos y refresco parcial rápido (`DU` / `GL16`).
- Pluma/lápiz en escala de grises, borrador, grosores, formas básicas (línea, rectángulo, círculo) y relleno.
- Plantillas de fondo (blanco, cuadrícula, punteado, renglones) y pila deshacer/rehacer.
- Galería de bocetos con guardado atómico y exportación a PNG/BMP.

---

## Compilación y pruebas en PC

```powershell
# Compilar binario headless para PC
python build.py host

# Pruebas unitarias + previsualizaciones PNG (600x800, 1072x1448, 1236x1648, 1860x2480)
python build.py test

# Solo binario estático ARMv7hf para Kindle
python build.py kindle

# Generar portada/ícono y empaquetar dist/ (incluye licencias y disclaimer)
python build.py package

# Release completa (tests + package + .zip)
python build.py release
```

---

## Instalación en tu Kindle

1. Copia el contenido de `dist/` a `/mnt/us/`:
   - `dist/documents/Pizarra.sh` → `/mnt/us/documents/Pizarra.sh`
   - `dist/games/kindle-pizarra/` → `/mnt/us/games/kindle-pizarra/`
2. Ábrelo desde la **Biblioteca** (tocando **Pizarra**) o desde **kTerm**:
   ```sh
   sh /mnt/us/games/kindle-pizarra/kterm_run.sh
   ```

---

## Licencia, IA y exención de responsabilidad

- **Licencia:** distribuido bajo **[GNU GPL-3.0-or-later](LICENSE)** (enlazado estáticamente con `FBInk`). La fuente **Roboto** está bajo **[Apache-2.0](assets/fonts/LICENSE-Apache-2.0.txt)** (ver [NOTICE.txt](assets/fonts/NOTICE.txt)).
- **Uso de IA:** este proyecto fue generado y documentado con asistencia de **Inteligencia Artificial (IA)**.
- **Obra original:** código, portada e interfaz creados desde cero sin recursos ni marcas de aplicaciones comerciales.
- **Sin garantía / uso bajo tu propio riesgo:** se entrega **"tal cual" (*AS IS*)**, sin garantías ni responsabilidad por daños, pérdida de datos o fallos en el dispositivo. Lee el aviso completo en [DISCLAIMER.md](DISCLAIMER.md).
- **Marcas registradas:** proyecto independiente sin afiliación ni respaldo de Amazon ni de Microsoft. *Kindle* es una marca registrada de Amazon.com, Inc.
