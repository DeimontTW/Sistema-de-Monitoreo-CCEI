# Monitor de Asientos y Ocupación — Biblioteca CCEI (UADY)

Proyecto final de la asignatura **Cálculo Integral**
**Universidad Autónoma de Yucatán (UADY)** — Facultad de Matemáticas  
**Licenciatura en Ingeniería de Software**  
**Profesora:** Safira Amigai Pech Chi  

---

## Presentación general

Este proyecto propone un sistema integral de monitoreo anónimo de ocupación en tiempo real para la biblioteca del **Campus de Ciencias Exactas e Ingenierías (CCEI - UADY)**. Su objetivo es ayudar al estudiantado a conocer la disponibilidad real de escritorios individuales, mesas compartidas, sillones y cubículos antes de trasladarse, y brindar a la administración evidencia cuantitativa a largo plazo sobre el uso del espacio.

El sistema se divide en dos componentes:
1. **Componente físico-electrónico (simulado en Wokwi):** Basado en Arduino Mega 2560, reloj en tiempo real DS1307 y celdas de carga con amplificador HX711. El peso se evalúa únicamente de forma local en el sensor para emitir estados binarios anónimos (`0` = libre, `1` = ocupado) a paso fijo de $\Delta t = 1\text{ s}$.
2. **Componente de software (aplicación web autónoma):** Procesa las series binarias mediante **Cálculo Integral** (Sumas de Riemann para ocupación acumulada $O_k$ y probabilidades $P_k$, Teorema del Valor Medio para $T_{\text{prom}}$, Disponibilidad $D$, Área entre curvas $A$ para mesas ocupadas parcialmente y Regla de Simpson $\Delta_{j,k}$ para afinidad entre asientos). Incluye cuatro vistas: **Mapa**, **Datos para alumnos y visitantes**, **Informe y alertas de monitoreo (administrativo)** y **Cálculos en crudo**.

---

## Integrantes del equipo

- Acosta Chan Andrea Monserrat
- Herrera Alcocer Diego Alfonso
- López Mis Jocelyn Nicte-ha
- Padilla Cortés Germán de Jesús
- Suárez Casanova Saúl Enrique

---

## Estructura del repositorio

```text
├── hardware/                 # Código fuente (.ino), diagram.json y libraries.txt para Wokwi / Arduino Mega
├── Prototipo SOFTWARE.html   # Aplicación web autónoma (HTML único ejecutable en navegador)
└── README.md                 # Documentación inicial e instrucciones de ejecución
```

---

## Instrucciones para ejecutar el sistema

### 1. Prototipo de Hardware (Wokwi)
- Si se desea probar o inspeccionar el prototipo de hardware, los archivos fuente se encuentran en la carpeta `hardware/` dentro de este repositorio.
- Para probarlo directamente en línea y sin necesidad de cargar nada, accede al siguiente enlace del proyecto público en Wokwi:  
  👉 **https://wokwi.com/projects/482405498827569153**

### 2. Prototipo de Software (Aplicación Web)
- Si se desea probar el prototipo en software (la app web), descarga y ejecuta directamente el archivo **`Prototipo SOFTWARE.html`** en cualquier navegador web moderno (Chrome, Edge, Firefox, Safari). Es un archivo HTML independiente y ejecutable que no requiere instalación ni servidor local.

### 3. Simulación de tráfico en tiempo real
- Al abrir `Prototipo SOFTWARE.html`, se puede simular el tráfico de personas dentro del sistema dando clic en **`▶ Reproducir`** en la parte superior derecha, pudiendo variar la velocidad (`1x`, `3x`, `10x`, `20x`) para observar el dinamismo del sistema y cómo cambian los asientos y cálculos en tiempo real.

### 4. Prueba de la sección administrativa
- Para probar la pestaña **Informe y alertas de monitoreo (administrativo)**, es necesario dar clic en **`▶ Simular evolución semanal`**; el sistema simulará el paso de las semanas generando informes en fechas de corte semanales y evaluando automáticamente qué alertas corresponden a ocurrencias fugaces, cuáles pasan a seguimiento y cuáles se confirman como problemas persistentes.
