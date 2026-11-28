#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <unistd.h>
#endif
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <system_error>
using namespace std;

const double PI = 3.141592653589793;

// FUNCION PARA LIMPIAR PANTALLA
void limpiarPantalla() {
#ifdef _WIN32
    system("cls");
#else
    cout << "\033[2J\033[H" << flush;
#endif
}

// FUNCION PARA PAUSAR PANTALLA
void pausar() {
    cout << "\nPresione Enter para continuar...";
    string linea;
    getline(cin, linea);
}

// LEER UN NUMERO COMPLETO Y VALIDAR SU RANGO
template <typename T>
T leerNumero(const char* mensaje, T minimo, T maximo, bool incluyeMinimo = true) {
    while (true) {
        cout << mensaje;
        string linea;
        if (!getline(cin, linea)) {
            cout << "\nFin de la entrada. Saliendo del programa...\n";
            exit(EXIT_SUCCESS);
        }

        istringstream entrada(linea);
        T valor;
        if (entrada >> valor && (entrada >> ws).eof() &&
            (valor > minimo || (incluyeMinimo && valor == minimo)) && valor <= maximo) {
            return valor;
        }
        cout << "Entrada no valida. Ingrese un numero del tipo y rango solicitados.\n";
    }
}

double leerReal(const char* mensaje, bool admiteCero) {
    return leerNumero(mensaje, 0.0, numeric_limits<double>::max(), admiteCero);
}

int leerIntervalos(const char* mensaje) {
    return leerNumero(mensaje, 1, numeric_limits<int>::max());
}

// DATOS DEL SISTEMA
void ingresarDatos(double& area, double& drenaje, double& duracion, double& tiempo, int& intervalos,
                   double& profundidadMaxima) {
    limpiarPantalla();
    cout << "\t -----------------------------------\n";
    cout << "\t|    INGRESO DE DATOS DEL SISTEMA   |\n";
    cout << "\t -----------------------------------\n\n";
    area = leerReal("Ingrese el area de la cuenca (m2, > 0)      : ", false);
    drenaje = leerReal("Ingrese la capacidad de drenaje (m3/h, >= 0) : ", true);
    duracion = leerReal("Ingrese la duracion de la lluvia (h, > 0)    : ", false);
    tiempo = leerReal("Ingrese el tiempo transcurrido (h, >= 0)   : ", true);
    intervalos = leerIntervalos("Ingrese el numero de intervalos (entero > 0) : ");
    profundidadMaxima = leerReal("Ingrese la profundidad maxima admisible (cm, > 0): ", false);
}

// TIPO DE LLUVIA
int seleccionarLluvia() {
    limpiarPantalla();
    cout << "\t -----------------------------------\n";
    cout << "\t|          TIPO DE LLUVIA           |\n";
    cout << "\t -----------------------------------\n";
    cout << "1. Constante\n";
    cout << "2. Creciente\n";
    cout << "3. Variable\n\n";
    return leerNumero("Elija una opcion (1-3): ", 1, 3);
}

// ESTRUCTURA PARA ALMACENAR LOS RESULTADOS DE LA SIMULACION
struct Resultados {
    double acumulado;
    double entrada;
    double salida;
    double maximoAcumulado;
};

// LIMITE DE VOLUMEN (m3) PARA AGUA DISTRIBUIDA UNIFORMEMENTE SOBRE LA CUENCA
double calcularVolumenAdmisible(double area, double profundidadMaxima) {
    long double volumen = area * (profundidadMaxima / 100.0L);
    if (volumen > numeric_limits<double>::max()) {
        return numeric_limits<double>::infinity();
    }
    return static_cast<double>(volumen);
}

// UMBRALES PROPUESTOS PARA EL MODELO ACADEMICO, NO SON ESTANDARES OFICIALES
const char* nivelAlerta(double volumen, double volumenAdmisible) {
    // COMPARAR EL VOLUMEN CON UNA FRACCION DEL LIMITE EQUIVALE A COMPARAR PROFUNDIDADES
    if (volumen == 0) {
        return "NORMAL";
    }
    if (volumen >= volumenAdmisible) {
        return "CRÍTICA";
    }
    if (volumen >= static_cast<double>(volumenAdmisible * 0.8L)) {
        return "ALTA";
    }
    if (volumen >= volumenAdmisible * 0.5) {
        return "PREVENTIVA";
    }
    return "NORMAL";
}

// MOSTRAR LA PROFUNDIDAD DEL AGUA QUE QUEDA SOBRE LA SUPERFICIE
void mostrarAlertas(const Resultados& resultado, double area, double profundidadMaxima,
                    double volumenAdmisible) {
    if (!isfinite(volumenAdmisible) || volumenAdmisible <= 0) {
        cout << "El volumen admisible excede el rango numerico. Revise el area y la profundidad.\n";
        return;
    }

    long double profundidadActual = (static_cast<long double>(resultado.acumulado) / area) * 100;
    long double profundidadPico =
        (static_cast<long double>(resultado.maximoAcumulado) / area) * 100;
    long double porcentaje = (profundidadActual / profundidadMaxima) * 100;

    streamsize precisionAnterior = cout.precision(12);
    cout << "PROFUNDIDAD ACTUAL DEL AGUA       : " << profundidadActual << " cm\n";
    cout << "MAXIMA PROFUNDIDAD ALCANZADA      : " << profundidadPico << " cm\n";
    cout << "VOLUMEN MAXIMO ADMISIBLE          : " << volumenAdmisible << " m³\n";
    cout << "PORCENTAJE DEL LIMITE ADMISIBLE   : " << porcentaje << " %\n";
    cout << "NIVEL DE ALERTA ACTUAL            : "
         << nivelAlerta(resultado.acumulado, volumenAdmisible) << "\n";
    cout << "MAXIMO NIVEL DE ALERTA ALCANZADO  : "
         << nivelAlerta(resultado.maximoAcumulado, volumenAdmisible) << "\n";
    cout.precision(precisionAnterior);
}

// TIPO DE LLUVIA - INTENSIDAD DE LLUVIA(mm/h)
double calcularIntensidad(int tipo, double t, double T) {
    // SE EVALUA EL PERFIL HASTA T PARA CERRAR EL ULTIMO TRAPECIO
    switch (tipo) {
        case 1:
            return 30.0;  // CONSTANTE
        case 2:
            return 10.0 + 40.0 * (t / T);  // CRECIENTE
        case 3:
            return 10.0 + 40.0 * sin(PI * (t / T));  // VARIABLE
        default:
            return 0.0;
    }
}

// CONVERTIR INTENSIDAD DE LLUVIA A CAUDAL DE ENTRADA (m³/h)
double calcularCaudal(double area, double intensidad) { return area * (intensidad / 1000.0); }

// ESCRIBIR UN PUNTO DE LA MISMA SIMULACION QUE USA EL MENU
void escribirPunto(ostream* archivo, double t, double intensidad, double caudal, double drenaje,
                   double acumulado, double volumenAdmisible) {
    if (archivo) {
        *archivo << t << "," << intensidad << "," << caudal << "," << drenaje << "," << acumulado
                 << "," << volumenAdmisible << "\n";
    }
}

// METODO DEL TRAPECIO COMPUESTO Y BALANCE DE VOLUMENES
Resultados calcularAcumulacion(int tipo, double area, double drenaje, double t, double T,
                               int intervalos, double volumenAdmisible, ostream* archivo) {
    double finLluvia = min(t, T);
    double dt = finLluvia / intervalos;
    Resultados resultado{};

    double intensidadInicial = calcularIntensidad(tipo, 0, T);
    double caudalAnterior = calcularCaudal(area, intensidadInicial);
    escribirPunto(archivo, 0, intensidadInicial, caudalAnterior, drenaje, 0, volumenAdmisible);

    if (t == 0) {
        return resultado;
    }

    for (int i = 0; i < intervalos; i++) {
        double tiempoPunto = finLluvia * (static_cast<double>(i + 1) / intervalos);
        double intensidad = calcularIntensidad(tipo, tiempoPunto, T);
        double caudal = calcularCaudal(area, intensidad);

        // VOLUMEN DE ENTRADA POR EL TRAPECIO Y SALIDA LIMITADA AL AGUA DISPONIBLE
        double aguaEntrante = ((caudalAnterior + caudal) / 2.0) * dt;
        resultado.entrada += aguaEntrante;
        if (!isfinite(resultado.entrada)) {
            return resultado;
        }
        double disponible = resultado.acumulado + aguaEntrante;
        double aguaSaliente = min(drenaje * dt, disponible);
        resultado.salida += aguaSaliente;
        resultado.acumulado = disponible - aguaSaliente;
        resultado.maximoAcumulado = max(resultado.maximoAcumulado, resultado.acumulado);

        escribirPunto(archivo, tiempoPunto, intensidad, caudal, drenaje, resultado.acumulado,
                      volumenAdmisible);
        caudalAnterior = caudal;
    }

    // EN T SE REGISTRA LA CAIDA A CERO SIN AGREGAR VOLUMEN DE LLUVIA
    if (t >= T) {
        escribirPunto(archivo, T, 0, 0, drenaje, resultado.acumulado, volumenAdmisible);
    }

    // DESPUES DE LA LLUVIA SOLO SALE EL AGUA QUE QUEDA ACUMULADA
    if (t > T) {
        double aguaSaliente = min(drenaje * (t - T), resultado.acumulado);
        if (drenaje > 0 && resultado.acumulado > 0 && aguaSaliente == resultado.acumulado) {
            double tiempoVaciado = T + resultado.acumulado / drenaje;
            if (tiempoVaciado > T && tiempoVaciado < t) {
                escribirPunto(archivo, tiempoVaciado, 0, 0, drenaje, 0, volumenAdmisible);
            }
        }
        resultado.salida += aguaSaliente;
        resultado.acumulado -= aguaSaliente;
        escribirPunto(archivo, t, 0, 0, drenaje, resultado.acumulado, volumenAdmisible);
    }
    return resultado;
}

// CADA EJECUCION USA SUS PROPIOS ARCHIVOS AUXILIARES
string nombreAuxiliarCSV() {
#ifdef _WIN32
    return "datos-" + to_string(GetCurrentProcessId());
#else
    return "datos-" + to_string(getpid());
#endif
}

// PUBLICAR EL CSV SOLO DESPUES DE ESCRIBIRLO Y CERRARLO CORRECTAMENTE
Resultados exportarDatos(int tipo, double area, double drenaje, double tiempo, double T,
                         int intervalos, double volumenAdmisible, bool& csvCorrecto,
                         const string& copiaGrafica = "") {
    string temporal = nombreAuxiliarCSV() + ".tmp";
    ofstream archivo(temporal);
    bool temporalAbierto = archivo.is_open();
    if (temporalAbierto) {
        archivo << setprecision(numeric_limits<double>::max_digits10)
                << "Tiempo,Intensidad,CaudalEntrada,Drenaje,Volumen,VolumenMaximoAdmisible\n";
    }
    bool limiteValido = isfinite(volumenAdmisible) && volumenAdmisible > 0;
    Resultados resultado =
        calcularAcumulacion(tipo, area, drenaje, tiempo, T, intervalos, volumenAdmisible,
                            temporalAbierto && limiteValido ? &archivo : nullptr);
    archivo.close();
    csvCorrecto = false;
    error_code error;
    if (archivo && limiteValido && isfinite(resultado.entrada) && isfinite(resultado.salida)) {
        if (!copiaGrafica.empty()) {
            filesystem::copy_file(temporal, copiaGrafica,
                                  filesystem::copy_options::overwrite_existing, error);
        }
        if (!error) {
            filesystem::rename(temporal, "datos.csv", error);
            csvCorrecto = !error;
        }
    }
    if (temporalAbierto && !csvCorrecto) {
        filesystem::remove(temporal, error);
    }
    return resultado;
}

// USAR LA CARPETA DEL EJECUTABLE PARA ENCONTRAR EL SCRIPT Y EL CSV
void usarCarpetaEjecutable() {
    error_code error;
#ifdef _WIN32
    wchar_t ruta[32768];
    DWORD longitud = GetModuleFileNameW(nullptr, ruta, 32768);
    if (longitud == 0 || longitud >= 32768) {
        return;
    }
    filesystem::path ejecutable(ruta);
#else
    filesystem::path ejecutable = filesystem::read_symlink("/proc/self/exe", error);
#endif
    if (!error) {
        filesystem::current_path(ejecutable.parent_path(), error);
    }
}

// MENU PRINCIPAL
int mostrarMenu(bool csvCorrecto) {
    limpiarPantalla();

    cout << "\t -----------------------------------\n";
    cout << "\t|     SIMULADOR DE INUNDACIONES     |\n";
    cout << "\t -----------------------------------\n";
    cout << "1. Datos del sistema\n";
    cout << "2. Resultados de la simulacion\n";
    cout << "3. Mostrar gráfica\n";
    cout << "4. Nueva simulación\n";
    cout << "5. Salir\n\n";

    if (!csvCorrecto) {
        cout << "No se pudo actualizar datos.csv para esta simulacion.\n";
    }
    return leerNumero("Elija una opcion (1-5): ", 1, 5);
}

// MODIFICAR LOS DATOS DEL SISTEMA
void modificarDatos(double& area, double& drenaje, double& duracion, double& tiempo,
                    int& intervalos, double& profundidadMaxima) {
    int opcion;

    do {
        limpiarPantalla();

        cout << "\t -----------------------------------\n";
        cout << "\t|          MODIFICAR DATOS          |\n";
        cout << "\t -----------------------------------\n\n";
        cout << "1. Area de la cuenca\n";
        cout << "2. Capacidad de drenaje\n";
        cout << "3. Duracion de la lluvia\n";
        cout << "4. Tiempo transcurrido\n";
        cout << "5. Numero de intervalos\n";
        cout << "6. Profundidad maxima admisible\n";
        cout << "7. Volver al menu anterior\n\n";
        opcion = leerNumero("Elija una opcion (1-7): ", 1, 7);

        limpiarPantalla();

        switch (opcion) {
            case 1:
                area = leerReal("Nueva area (m2, > 0): ", false);
                break;

            case 2:
                drenaje = leerReal("Nuevo drenaje (m3/h, >= 0): ", true);
                break;

            case 3:
                duracion = leerReal("Nueva duracion (h, > 0): ", false);
                break;

            case 4:
                tiempo = leerReal("Nuevo tiempo transcurrido (h, >= 0): ", true);
                break;

            case 5:
                intervalos = leerIntervalos("Nuevo numero de intervalos (entero > 0): ");
                break;

            case 6:
                profundidadMaxima =
                    leerReal("Nueva profundidad maxima admisible (cm, > 0): ", false);
                break;

            case 7:
                break;
        }

    } while (opcion != 7);
}

// ABRIR LA GRAFICA SOLO CON UN CSV ACTUALIZADO
void mostrarGrafica(const string& copiaGrafica) {
    error_code error;
    if (!filesystem::is_regular_file("GRAFICA.py", error)) {
        cout << "No se encontro GRAFICA.py junto al ejecutable.\n";
        return;
    }
    cout << "Generando gráfica de resultados..." << endl;
#ifdef _WIN32
    string comando =
        system("python --version >nul 2>&1") == 0 ? "python GRAFICA.py " : "python3 GRAFICA.py ";
#else
    string comando = "python3 GRAFICA.py ";
#endif
    comando += copiaGrafica;
    if (system(comando.c_str()) != 0) {
        cout << "No se pudo mostrar la grafica. Revise Python y el mensaje anterior.\n";
    }
}

// FUNCION PRINCIPAL
int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    int opcion, subopcion, tipo, intervalos;
    double area, drenaje, tiempo, duracion, profundidadMaxima;
    bool csvCorrecto;

    usarCarpetaEjecutable();
    ingresarDatos(area, drenaje, duracion, tiempo, intervalos, profundidadMaxima);
    tipo = seleccionarLluvia();

    double volumenAdmisible = calcularVolumenAdmisible(area, profundidadMaxima);
    Resultados resultado = exportarDatos(tipo, area, drenaje, tiempo, duracion, intervalos,
                                         volumenAdmisible, csvCorrecto);

    do {
        opcion = mostrarMenu(csvCorrecto);

        limpiarPantalla();

        switch (opcion) {
            case 1: {
                double intensidad =
                    tiempo < duracion ? calcularIntensidad(tipo, tiempo, duracion) : 0;
                double caudal = calcularCaudal(area, intensidad);
                cout << "\t --------------------------------------\n";
                cout << "\t|      DATOS DEL SISTEMA SIMULADO      |\n";
                cout << "\t --------------------------------------\n\n";
                cout << "AREA DE LA CUENCA      : " << area << " m²" << endl;
                cout << "DURACION DE LA LLUVIA  : " << duracion << " h" << endl;
                cout << "TIEMPO TRANSCURRIDO    : " << tiempo << " h" << endl;
                cout << "CAUDAL DE ENTRADA      : " << caudal << " m³/h" << endl;
                cout << "CAPACIDAD DE DRENAJE   : " << drenaje << " m³/h" << endl;
                cout << "PROFUNDIDAD MAXIMA ADMISIBLE : " << profundidadMaxima << " cm" << endl
                     << endl;
                break;
            }
            case 2:
                cout << "\t --------------------------------------\n";
                cout << "\t|      RESULTADOS DE LA SIMULACION      |\n";
                cout << "\t --------------------------------------\n\n";
                if (!isfinite(resultado.entrada) || !isfinite(resultado.salida)) {
                    cout << "Los volumenes exceden el rango numerico. Reduzca los datos "
                            "ingresados.\n";
                    break;
                }
                cout << "VOLUMEN DE ENTRADA   : " << resultado.entrada << " m³" << endl;
                cout << "VOLUMEN DE SALIDA    : " << resultado.salida << " m³" << endl;
                cout << "VOLUMEN ACUMULADO    : " << resultado.acumulado << " m³" << endl << endl;
                mostrarAlertas(resultado, area, profundidadMaxima, volumenAdmisible);
                break;
            case 3: {
                string copiaGrafica = nombreAuxiliarCSV() + ".csv";
                resultado = exportarDatos(tipo, area, drenaje, tiempo, duracion, intervalos,
                                          volumenAdmisible, csvCorrecto, copiaGrafica);
                if (csvCorrecto) {
                    mostrarGrafica(copiaGrafica);
                } else {
                    cout << "No se pudo exportar datos.csv. Se cancelo la grafica.\n";
                }
                error_code error;
                filesystem::remove(copiaGrafica, error);
                break;
            }
            case 4:
                do {
                    limpiarPantalla();
                    cout << "\t --------------------------------------\n";
                    cout << "\t|        MODIFICAR SIMULACION         |\n";
                    cout << "\t --------------------------------------\n\n";
                    cout << "1. Cambiar datos del sistema" << endl;
                    cout << "2. Cambiar tipo de lluvia" << endl;
                    cout << "3. Volver al menu principal\n" << endl;
                    subopcion = leerNumero("Elija una opcion (1-3): ", 1, 3);

                    switch (subopcion) {
                        case 1:
                            modificarDatos(area, drenaje, duracion, tiempo, intervalos,
                                           profundidadMaxima);
                            break;
                        case 2:
                            tipo = seleccionarLluvia();
                            break;
                        case 3:
                            break;
                    }

                } while (subopcion != 3);
                volumenAdmisible = calcularVolumenAdmisible(area, profundidadMaxima);
                resultado = exportarDatos(tipo, area, drenaje, tiempo, duracion, intervalos,
                                          volumenAdmisible, csvCorrecto);
                break;
            case 5:
                limpiarPantalla();
                cout << "Saliendo del programa..." << endl;
                break;
        }
        if (opcion != 4 && opcion != 5) {
            pausar();
        }
    } while (opcion != 5);

    return 0;
}
