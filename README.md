# Auto Deco Gratis

Mod original y gratuito para Geometry Dash Android 2.2091 con Geode 6.1.0.

En el editor de niveles, pulsa **DECO** para colocar pequeños engranajes decorativos en esquinas exteriores de bloques sólidos. El mod evita duplicados cercanos y añade la generación como una sola acción de deshacer. Por seguridad, cada pulsación añade como máximo 300 detalles.

## Compilar

Necesitas el Geode SDK y la Geode CLI configurados para compilar mods. En una terminal dentro de este proyecto:

```sh
geode build
```

El flujo de GitHub Actions incluido compila paquetes Android de 32 y 64 bits. Después, instala el archivo `.geode` desde Geode en el dispositivo donde tengas Geometry Dash 2.2091.

Este proyecto no incluye ni redistribuye Geometry Dash, Geode ni el mod de pago al que sirve como alternativa.
