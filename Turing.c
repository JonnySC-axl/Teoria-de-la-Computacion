#include <stdio.h>
#include <stdlib.h> 
#include <string.h> 
#include <time.h>

#define MAX_LEN 100000
#define MAZ_ANIM 20
#define MAX_ESTADOS 16
#define MAX_SIMBOLOS 16
#define NO_SIMBOLOS ((size_t) - 1)

#define ARCHIVO_SALIDA "salida.txt"
#define LIMITE_BYTES 100000000ULL

enum{ Q0, Q1, Q2, Q3, Q4 };

typedef enum{
    CONTINUA,
    ACEPTA,
    RECHAZA
}Resultado;

typedef struct{
    int existe;
    size_t sig;
    char escribe;
    char mov;
}Trans;

typedef struct{
    char *cinta;
    size_t tam;
    size_t largo;
    size_t cabeza;
    size_t estado;
    unsigned long long pasos;
}Maquina;

size_t cestados;
size_t csimbolos;
char simbolos[MAX_SIMBOLOS + 1];
char blanco;
size_t inicial;
size_t finales[MAX_ESTADOS];
size_t cfinales;
Trans tabla[MAX_ESTADOS][MAX_SIMBOLOS];

size_t indiceSimbolo(char c){
    for(size_t i = 0; i < csimbolos; i++)
        if(simbolos[i] == c)
            return i;
    return NO_SIMBOLOS;
}

int esFinal(size_t estado){
    for(size_t i = 0; i < cfinales; i++)
        if(estado == finales[i])
            return 1;
    return 0;
}

void limpiarTabla(void){
    for(size_t e = 0; e < MAX_ESTADOS; e++)
        for(size_t s = 0; s < MAX_SIMBOLOS; s++)
            tabla[e][s].existe = 0;
}

int ponerTrans(size_t e, char lee, size_t sig, char escribe, char mov){
    size_t s = indiceSimbolo(lee);

    if(e >= cestados || sig >= cestados){
        fprintf(stderr, "Estado fuera de rango en delta (q%zu, %c) \n", e, lee);
        return 0;
    }

    if(s == NO_SIMBOLOS || indiceSimbolo(escribe) == NO_SIMBOLOS){
        fprintf(stderr, "Simbolo desconocido en delta q%zu, %c \n", e, lee);
        return 0;
    }
    if(mov != 'L' && mov != 'R'){
        fprintf(stderr, "Direccion '%c' invalida en delta q%zu, %c", mov, e, lee);
        return 0;
    }
    if(tabla[e][s].existe){
        fprintf(stderr, "delta q%zu, %c esta repetida \n", e, lee);
        return 0;
    }

    tabla[e][s].existe =1;
    tabla[e][s].sig = sig;
    tabla[e][s].escribe = escribe;
    tabla[e][s].mov = mov;
    return 1;
}

void inicializarTabla(void){
    cestados = 5;
    csimbolos = 5;
    simbolos[0] = '0';
    simbolos[1] = '1';
    simbolos[2] = 'X';
    simbolos[3] = 'Y';
    simbolos[4] = 'B';
    simbolos[5] = '\0';
    blanco = 'B';
    inicial = Q0;
    cfinales = 1;
    finales[0] = Q4;

    limpiarTabla();

    ponerTrans(Q0, '0', Q1, 'X', 'R');
    ponerTrans(Q0, 'Y', Q3, 'Y', 'R');

    ponerTrans(Q1, '0', Q1, '0', 'R');
    ponerTrans(Q1, '1', Q2, 'Y', 'L');
    ponerTrans(Q1, 'Y', Q1, 'Y', 'R');

    ponerTrans(Q2, '0', Q2, '0', 'L');
    ponerTrans(Q2, 'X', Q0, 'X', 'R');
    ponerTrans(Q2, 'Y', Q2, 'Y', 'L');

    ponerTrans(Q3, 'Y', Q3, 'Y', 'R');
    ponerTrans(Q3, 'B', Q4, 'B', 'R');
}

void cargarTabla(const char *nombre_archivo){
    FILE *f = fopen(nombre_archivo, "r");
    if(!f){
        fprintf(stderr, "No se encuentra el archivo %s \n", nombre_archivo);
        exit(1);
    }

    if(fscanf(f, "%zu %zu", &cestados, &csimbolos) != 2 || cestados == 0 || cestados > MAX_ESTADOS || csimbolos == 0 || csimbolos > MAX_SIMBOLOS){
        fprintf(stderr, "Dimensiones invalidas:\n Max estados: %d \n, MAX simbolos: %d \n", MAX_ESTADOS, MAX_SIMBOLOS);
        exit(1);
    }


    for(size_t i = 0; i < csimbolos; i++){
        char buf[8];
        if(fscanf(f, "%7s", buf) != 1){
            fprintf(stderr, "Faltan simbolos del alfabeto \n");
            exit(1);
        }
        simbolos[i] = buf[0];
    }
    simbolos[csimbolos] = '\0';
    blanco = simbolos[csimbolos - 1];

    if(fscanf(f, "%zu", &inicial) != 1 || inicial >= cestados){
        fprintf(stderr, "Estado inicial invalido\n");
        exit(1);
    }

    if(fscanf(f, "%zu", &cfinales) != 1 || cfinales > cestados){
        fprintf(stderr, "Numero de estados finales invalido\n");
        exit(1);
    }
    for(size_t i = 0; i < cfinales; i++){
        if(fscanf(f, "%zu", &finales[i]) != 1 || finales[i] >= cestados){
            fprintf(stderr, "Estado final invalido\n");
            exit(1);
        }
    }

    limpiarTabla();

    size_t estado, sig;
    char lee[8], escribe[8], move[8];
    while(fscanf(f, "%zu %7s %zu %7s %7s", &estado, lee, &sig, escribe, move) == 5){
        if(!ponerTrans(estado, lee[0], sig, escribe[0], move[0])){
            fclose(f);
            exit(1);
        }
    }
    fclose(f);
}

void imprimirTabla(void){
    size_t ntrans = 0;

    printf("Alfabeto de cinta { ");
    for(size_t i = 0; i < csimbolos; i++)
        printf("%c%s", simbolos[i], (i < csimbolos - 1) ? ". " : "");
    printf("} \n");
    printf("Estado incial: q%zu \n", inicial);
    printf("Estados finales: { ");
    for(size_t i = 0; i < cfinales; i++)
        printf("q%zu%s", finales[i], (i < cfinales - 1) ? ". " : "");
    printf(" } \n\n");

    printf(" %-6s", "Estado");
    for(size_t s = 0; s < csimbolos; s++)
        printf("    %c     ", simbolos[s]);
    printf("\n ------");
    for(size_t s = 0; s < csimbolos; s++)
        printf(" ---------");
    printf("\n");

    for(size_t e = 0; e < cestados; e++){
        char prefijo[3] = "  ";
        if(e == inicial)  prefijo[0] = '>';
        if(esFinal(e))    prefijo[1] = '*';

        printf(" %sq%-3zu", prefijo, e);
        for(size_t s = 0; s < csimbolos; s++){
            Trans t = tabla[e][s];
            if(t.existe){
                char celda[16];
                snprintf(celda, sizeof celda, "(q%zu,%c,%c)", t.sig, t.escribe, t.mov);
                printf(" %-9s", celda);
                ntrans++;
            } else {
                printf("     -    ");
            }
        }
        printf("\n");
    }

    printf("Leyenda: > estado incial * estado final \n");
    printf("Transiciones definidas: %zu de %zu celdas \n", ntrans, cestados * csimbolos);
}

int iniciarMaquina(Maquina *m, const char *cadena, size_t largo){
    m->tam = largo + 2;
    m->cinta = malloc(m->tam);

    if(!m->cinta){
        fprintf(stderr, "Error al reservar memoria para la cinta \n");
        return 0;
    }

    memcpy(m->cinta, cadena, largo);
    for(size_t i = largo; i < m->tam; i++)
        m->cinta[i] = blanco;

    m->largo = largo;
    m->cabeza = 0;
    m->estado = inicial;
    m->pasos = 0;
    return 1;
}

void liberarMaquina(Maquina *m){
    free(m->cinta);
    m->cinta = NULL;
    m->tam = 0;
}

void imprimirMaquina(const Maquina *m){
    for(size_t i = 0; i < m->tam; i++)
        printf("[%c]", m->cinta[i]);
    printf("\n");
    for(size_t i = 0; i < m->cabeza; i++)
        printf("   ");
    printf(" ^\n");
    printf("Estado: q%zu   Cabeza: %zu   Pasos: %llu\n", m->estado, m->cabeza, m->pasos);
}

Resultado paso(Maquina *m){
    if(esFinal(m->estado))
        return ACEPTA;

    size_t s = indiceSimbolo(m->cinta[m->cabeza]);
    if(s == NO_SIMBOLOS)
        return RECHAZA;

    Trans t = tabla[m->estado][s];
    if(!t.existe)   
        return RECHAZA;

    if(t.mov == 'L' && m->cabeza == 0)
        return RECHAZA;

    m->cinta[m->cabeza] = t.escribe;
    m->estado = t.sig;

    if(t.mov == 'L'){
        m->cabeza--;
    }else {
        m->cabeza++;

        if(m->cabeza == m->tam){
            size_t nuevo = m->tam * 2;
            char *c = realloc(m->cinta, nuevo);
            if(!c){
                fprintf(stderr, "Error al cargar la cinta \n");
                return RECHAZA;
            }
            for(size_t i = m->tam; i < nuevo; i++)
                c[i] = blanco;
            m->cinta = c;
            m->tam = nuevo;
        }
    }

    m->pasos++;
    return CONTINUA;
}

size_t finDI(const Maquina *m){
    size_t fin = m->tam;
    while(fin > m->cabeza + 1 && m->cinta[fin - 1] == blanco)
        fin--;
    return fin;
}

void escribirDI(FILE *f, const Maquina *m){
    size_t fin = finDI(m);

    fwrite(m->cinta, 1, m->cabeza, f);
    if(m->cabeza > 0)
        fputc(' ', f);
    fprintf(f, "q%zu ", m->estado);
    fwrite(m->cinta + m->cabeza, 1, fin - m->cabeza, f);
    fputc('\n', f);
}

unsigned digitos(unsigned long long x){
    unsigned d = 1;
    while(x >= 10){
        x /= 10;
        d++;
    }
    return d;
}

unsigned long long longitudDI(const Maquina *m, unsigned ancho){
    return ancho + finDI(m) + (m->cabeza > 0) + 2 + (m->estado < 10 ? 1 : digitos(m->estado)) + 1;
}

Resultado ejecutar(Maquina *m, FILE *f){
    Resultado r;

    if(f){
        fprintf(f, "%6llu ", m->pasos);
        escribirDI(f, m);
    }

    while((r = paso(m)) == CONTINUA){
        if(f){
            fprintf(f, "%6llu ", m->pasos);
            escribirDI(f, m);
        }
    }
    return r;
}

unsigned long long pasosTeoricos(unsigned long long n){
    return 2 * n * n + 2 * n + 1;
}

int validarCadena(const char *cad, size_t largo){
    if(largo > MAX_LEN){
        fprintf(stderr, "La cadena mie %zu, el maximo es %d \n", largo, MAX_LEN);
        return 0;
    }

    for(size_t i = 0; i < largo; i++){
        if(cad[i] != '0' &&cad[i] != '1'){
            fprintf(stderr, "simbolo '%c' invalido en la posicion %zu, solo se aceptan 0 y 1 \n", cad[i], i + 1);
            return 0;
        }
    }
    return 1;
}

char *leerCadenaUsuario(size_t *largo){
    char *cad = malloc(MAX_LEN + 1);
    if(!cad){
        fprintf(stderr, "Error al reservar meoria para la cadena \n");
        return NULL;
    }

    size_t n = 0;
    int c, demasiado = 0;
    while((c = getchar()) != '\n' && c != EOF){
        if(c == '\r')
            continue;
        if(n < MAX_LEN)
            cad[n++] = (char)c;
        else 
            demasiado = 1;
    }
    cad[n] = '\0';

    if(demasiado){
        fprintf(stderr, "La cadena pasa de %d caracteres \n", MAX_LEN);
        free(cad);
        return NULL;
    }
    *largo = n;
    return cad;
}

size_t aleatorio(size_t max){
    size_t r = ((size_t)rand() << 15) ^ (size_t)rand();
    return r % max;
}

char *generarCadenas(int modo, size_t *largo){
    size_t n;
    if(modo == 1)
        n = 1 + aleatorio(MAX_LEN);
    else
        n = 2 * (1 + aleatorio(MAX_LEN / 2));

    char *cad = malloc(n + 1);
    if(!cad){
        fprintf(stderr, "Error al reservar memoria para la cadena \n");
        return NULL;
    }

    for(size_t i = 0; i < n; i++){
        if(modo == 1)  
            cad[i] = (rand() % 2) ? '1' : '0';
        else 
            cad[i] = (i < n / 2) ? '0' : '1';
    }
    cad[n] = '\0';

    *largo = n;
    return cad;
}

int leerOpcion(void){
    char buf[16];
    if(!fgets(buf, sizeof buf, stdin))
        return 0;
    return atoi(buf);
}

void pruebasBasicas(void){
    Maquina m;
    printf("\nTraza de \"0011\":\n");
    if(!iniciarMaquina(&m, "0011", 4))
        return;
    Resultado r = ejecutar(&m, stdout);
    printf("%s en %llu pasos (esperado: %llu)\n", r == ACEPTA ? "ACEPTADA" : "RECHAZADA", m.pasos, pasosTeoricos(2));
    liberarMaquina(&m);

    const char *pruebas[] = { "01", "000111", "0000011111", "", "0", "1", "10", "001", "011", "0101", "0110" };
    size_t npruebas = sizeof pruebas / sizeof pruebas[0];

    printf("\n %-12s %-10s %s\n", "Cadena", "Resultado", "Pasos");
    for(size_t i = 0; i < npruebas; i++){
        size_t largo = strlen(pruebas[i]);
        if(!iniciarMaquina(&m, pruebas[i], largo))
            return;
        r = ejecutar(&m, NULL);
        printf(" %-12s %-10s %llu", largo ? pruebas[i] : "(vacia)", r == ACEPTA ? "ACEPTADA" : "RECHAZADA", m.pasos);
        if(r == ACEPTA)
            printf("  (esperado: %llu)", pasosTeoricos(largo / 2));
        printf("\n");
        liberarMaquina(&m);
    }
}

void probarCadena(const char *cad, size_t largo){
    printf("Longitud: %zu\n", largo);
    if(largo <= 40)
        printf("Cadena: %s\n", largo ? cad : "(vacia)");
    else
        printf("Cadena: %.20s...%s\n", cad, cad + largo - 20);

    Maquina m;
    if(!iniciarMaquina(&m, cad, largo))
        return;

    clock_t inicio = clock();
    Resultado r = ejecutar(&m, largo <= 20 ? stdout : NULL);
    double seg = (double)(clock() - inicio) / CLOCKS_PER_SEC;

    printf("%s en %llu pasos (%.3f s)\n", r == ACEPTA ? "ACEPTADA" : "RECHAZADA", m.pasos, seg);
    if(r == ACEPTA)
        printf("Pasos esperados: %llu\n", pasosTeoricos(largo / 2));
    liberarMaquina(&m);
}

Resultado simularArchivo(Maquina *m, FILE *f, unsigned long long *escritos, unsigned long long *totales, unsigned long long *cortePaso){
    Resultado r;
    int cortado = 0;
    unsigned long long len;
    unsigned ancho = 7;
    unsigned long long umbral = 1000000ULL;

    *escritos = 0;
    *totales = 0;
    *cortePaso = 0;

    do{
        if(m->pasos >= umbral){
            ancho++;
            umbral *= 10;
        }
        len = longitudDI(m, ancho);
        *totales += len;


        if(!cortado && *escritos + len <= LIMITE_BYTES){
            fprintf(f, "%6llu", m->pasos);
            escribirDI(f, m);
            *escritos += len;
        } else if(!cortado){
            cortado = 1;
            *cortePaso = m->pasos;
        }
    }while((r = paso(m)) == CONTINUA);

    if(cortado){
        fprintf(f, "DI omitidas de la %llu a la %llu por tamanio \n", *cortePaso, m->pasos - 1);
        fprintf(f, "%6llu ", m->pasos);
        escribirDI(f, m);
    }
    return r;
}

void imprimirBytes(FILE *f, unsigned long long b){
    const char *u[] = { "B", "KB", "MB", "GB", "TB", "PB" };
    double x = (double)b;
    int i = 0;
    while(x >= 1000.0 && i < 5){
        x /= 1000.0;
        i++;
    }
    fprintf(f, "%llu bytes (%2.f %s)", b, x, u[i]);
}

void guardarSalida(const char *cad, size_t largo){
    FILE *f = fopen(ARCHIVO_SALIDA, "wb");
    if(!f){
        fprintf(stderr, "No se pudo crear %s\n", ARCHIVO_SALIDA);
        return;
    }
    setvbuf(f, NULL, _IOFBF, 1 << 20); 

    Maquina m;
    if(!iniciarMaquina(&m, cad, largo)){
        fclose(f);
        return;
    }

    fprintf(f, "Maquina de Turing para L = { 0^n 1^n | n >= 1 }\n");
    fprintf(f, "Longitud de la cadena: %zu\n", largo);
    fprintf(f, "Cadena: ");
    if(largo)
        fwrite(cad, 1, largo, f);
    else
        fprintf(f, "(vacia)");
    fprintf(f, "\n\nDescripciones instantaneas (paso  alfa q beta):\n");

    unsigned long long escritos, totales, corte;
    clock_t inicio = clock();
    Resultado r = simularArchivo(&m, f, &escritos, &totales, &corte);
    double seg = (double)(clock() - inicio) / CLOCKS_PER_SEC;

    FILE *salidas[2] = { f, stdout };
    for(int i = 0; i < 2; i++){
        FILE *o = salidas[i];
        fprintf(o, "\nResultado: %s\n", r == ACEPTA ? "ACEPTADA" : "RECHAZADA");
        fprintf(o, "Pasos: %llu", m.pasos);
        if(r == ACEPTA)
            fprintf(o, " (esperado 2n^2+2n+1 = %llu)", pasosTeoricos(largo / 2));
        fprintf(o, "\nTiempo: %.3f s\n", seg);
        fprintf(o, "DI escritas: ");
        imprimirBytes(o, escritos);
        fprintf(o, "\nArchivo con todas las DI: ");
        imprimirBytes(o, totales);
        fprintf(o, "\n");
        if(corte)
            fprintf(o, "Se omitieron las DI de la %llu a la %llu (limite de %llu MB)\n", corte, m.pasos - 1, LIMITE_BYTES / 1000000ULL);
    }
    printf("Salida guardada en %s\n", ARCHIVO_SALIDA);

    fclose(f);
    liberarMaquina(&m);
}

void procesarCadenas(const char *cad, size_t largo){
    printf("Longitud: %zu \n", largo);
    if(largo <= 40)
        printf("cadena %s \n", largo ? cad : "vacia");
    else 
        printf("Cadena %.20s...%s \n", cad, cad + largo - 20);

    if(largo <= 20){
        Maquina m;
        if(!iniciarMaquina(&m, cad, largo))
            return;
        ejecutar(&m, stdout);
        liberarMaquina(&m);
    }
    guardarSalida(cad, largo);
}

int main(int argc, char *argv[]){
    if(argc > 2){
        fprintf(stderr, "Uso: %s [tabla.txt]\n", argv[0]);
        return 1;
    }

    if(argc == 2)
        cargarTabla(argv[1]);
    else
        inicializarTabla();

    srand((unsigned)time(NULL));    

    imprimirTabla();

    int opcion;
    do{
        printf("\n1) Escribir cadena\n2) Cadena aleatoria\n" "3) Cadena del lenguaje (0^n 1^n)\n4) Pruebas basicas\n0) Salir\n> ");
        opcion = leerOpcion();

        char *cad = NULL;
        size_t largo = 0;

        switch(opcion){
            case 1:
                printf("Cadena (solo 0 y 1, max %d): ", MAX_LEN);
                cad = leerCadenaUsuario(&largo);
                if(cad && !validarCadena(cad, largo)){
                    free(cad);
                    cad = NULL;
                }
                break;
            case 2: cad = generarCadenas(1, &largo); break;
            case 3: cad = generarCadenas(2, &largo); break;
            case 4: pruebasBasicas();               break;
            case 0:                                 break;
            default: printf("Opcion invalida\n");
        }

        if(cad){
            procesarCadenas(cad, largo);
            free(cad);
        }
    } while(opcion != 0);

    return 0;
}
