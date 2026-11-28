import csv
from math import isfinite
from pathlib import Path
import sys


# LEER LOS DATOS EXPORTADOS POR EL SIMULADOR
def leer_datos(ruta):
    columnas = ["Tiempo", "Intensidad", "CaudalEntrada", "Drenaje", "Volumen"]
    columnas_con_limite = columnas + ["VolumenMaximoAdmisible"]
    puntos = []
    with ruta.open(encoding="utf-8", newline="") as archivo:
        lector = csv.DictReader(archivo, strict=True)
        if lector.fieldnames == columnas_con_limite:
            columnas = columnas_con_limite
        elif lector.fieldnames != columnas:
            raise ValueError("Los encabezados de datos.csv son incorrectos.")

        for fila in lector:
            if None in fila or any(fila[columna] is None for columna in columnas):
                raise ValueError(f"La fila {lector.line_num} tiene un numero incorrecto de campos.")
            punto = [float(fila[columna]) for columna in columnas]
            if any(not isfinite(valor) or valor < 0 for valor in punto):
                raise ValueError(f"La fila {lector.line_num} contiene un dato invalido.")
            if puntos and punto[0] < puntos[-1][0]:
                raise ValueError("Los tiempos de datos.csv deben estar en orden.")
            puntos.append(punto)

    if not puntos:
        raise ValueError("datos.csv no contiene puntos para graficar.")
    series = list(zip(*puntos))
    # LOS CSV ANTERIORES SE PUEDEN GRAFICAR SIN LA LINEA DEL LIMITE
    if columnas != columnas_con_limite:
        return (*series, None)

    limites = series.pop()
    if limites[0] <= 0 or any(limite != limites[0] for limite in limites):
        raise ValueError("El volumen maximo admisible debe ser positivo y constante.")
    return (*series, limites[0])


def main():
    nombre_csv = sys.argv[1] if len(sys.argv) > 1 else "datos.csv"
    ruta = Path(__file__).resolve().parent / nombre_csv
    try:
        tiempos, intensidades, caudales, drenajes, volumenes, volumen_admisible = leer_datos(ruta)
    except (OSError, ValueError, csv.Error) as error:
        print(f"No se pudo leer datos.csv: {error}", file=sys.stderr)
        return 1

    try:
        import matplotlib.pyplot as plt
    except ImportError as error:
        print(f"No se pudo cargar Matplotlib: {error}", file=sys.stderr)
        return 1

    fig, graficas = plt.subplots(3, 1, figsize=(10, 9), sharex=True)

    # GRAFICA 1: INTENSIDAD DE LLUVIA
    graficas[0].plot(tiempos, intensidades, color="blue", linewidth=2)
    graficas[0].set_title("Intensidad de lluvia")
    graficas[0].set_ylabel("Intensidad (mm/h)")
    graficas[0].grid(True)

    # GRAFICA 2: CAUDAL DE ENTRADA Y DRENAJE
    graficas[1].plot(tiempos, caudales, color="green",
                     linewidth=2, label="Caudal de entrada")
    graficas[1].plot(tiempos, drenajes, color="red",
                     linestyle="--", linewidth=2,
                     label="Capacidad de drenaje")
    graficas[1].set_title("Entrada de agua y capacidad de drenaje")
    graficas[1].set_ylabel("Caudal (m³/h)")
    graficas[1].legend()
    graficas[1].grid(True)

    # GRAFICA 3: VOLUMEN ACUMULADO
    graficas[2].plot(tiempos, volumenes, color="purple", linewidth=2, label="Volumen acumulado")
    if volumen_admisible is not None:
        graficas[2].axhline(volumen_admisible, color="darkorange", linestyle="--",
                            label="Volumen máximo admisible")
    graficas[2].legend()
    graficas[2].set_title("Evolucion del volumen acumulado")
    graficas[2].set_xlabel("Tiempo transcurrido (horas)")
    graficas[2].set_ylabel("Volumen (m³)")
    graficas[2].grid(True)

    fig.suptitle("SIMULADOR DE INUNDACIONES URBANAS", fontsize=14)
    plt.tight_layout()
    plt.show()
    return 0


if __name__ == "__main__":
    sys.exit(main())
