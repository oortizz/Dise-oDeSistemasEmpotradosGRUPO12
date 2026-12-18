# CROMA – Generador de paletas cromáticas

CROMA es un proyecto desarrollado para la asignatura de Diseño de Sistemas Empotrados, cuyo objetivo es facilitar la creación de paletas de colores para desarrolladores de videojuegos y artistas digitales.

El dispositivo permite capturar un color mediante un sensor TCS34725 y generar automáticamente diferentes combinaciones cromáticas a partir de él.

## Componentes principales

- Arduino UNO.
- Sensor de color TCS34725.
- Pantalla LCD 1602.
- LED RGB.
- Pulsador.

## Funcionalidades

- Captura de colores mediante el sensor.
- Generación de paletas monocromáticas, complementarias, análogas y triádicas.
- Visualización de los colores en el dispositivo físico.
- Comunicación con la aplicación web CROMA.
- Consulta del historial de paletas.
- Exportación de paletas en formatos CSV, TXT y PNG.

## Estructura del repositorio

- `Arduino/`: código fuente del dispositivo físico.
- `Aplicacion/`: aplicación web para visualizar, almacenar y exportar las paletas generadas.

## Tecnologías utilizadas

- Arduino / C++.
- HTML, CSS y JavaScript.
- Comunicación serie mediante USB.

## Autores

Proyecto desarrollado por el Grupo 12 para la asignatura de Diseño de Sistemas Empotrados (2026).
