#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

#define MAX_LINEA 256
#define MAX_IFS 100000
#define MARCA_FIN '\x01'

#define ARCHIVO_DERIVACIONES "derivaciones.txt"
#define AVANCE_CADA 1000

#define ARCHIVO_PSEUDOCODIGO "pseudocodigo.txt"
#define ESPACIOS_POR_NIVEL 4

typedef struct{
    char izq;
    char *der;
    size_t largo;
}Produccion;

Produccion *producciones = NULL;
size_t cproducciones = 0;
size_t capproducciones = 0;
char inicial = '\0';

char *forma = NULL;
size_t largoForma = 0;
size_t capForma = 0;
size_t pendientes = 0;

size_t n = 0;
size_t contIfs = 0;

char *salida = NULL;
size_t capSalida = 0;

size_t nivelMaximo = 0;

void errorGramatica(size_t numLinea, const char *mensaje){
    fprintf(stderr, "Error en la linea %zu del archivo %s \n", numLinea, mensaje);
    exit(1);
}

char *limpiarLinea(char *linea){
    size_t largo = strlen(linea);
    while(largo > 0 && isspace((unsigned char)linea[largo - 1]))
        linea[--largo] = '\0';

    while(*linea && isspace((unsigned char)*linea))
        linea++;
    return linea;
}

void agregarProduccion(char izq, const char *der, size_t largo){
    if(cproducciones == capproducciones){
        size_t nuevaCap = (capproducciones == 0) ? 8 : capproducciones * 2;
        Produccion *nuevo = realloc(producciones, nuevaCap * sizeof(Produccion));
        if(!nuevo){
            fprintf(stderr, "Error al reservar memoria para las producciones \n");
            exit(1);
        }
        producciones = nuevo;
        capproducciones = nuevaCap;
    }
    char *copia = malloc(largo + 1);
    if(!copia){
        fprintf(stderr, "Error al reservar memoria para una produccion \n");
        exit(1);
    }
    memcpy(copia, der, largo);
    copia[largo] = '\0';

    producciones[cproducciones].izq = izq;
    producciones[cproducciones].der = copia;
    producciones[cproducciones].largo = largo;
    cproducciones++;
}

void procesarAlternativa(char izq, const char *alt, size_t numLinea){
    char simbolos[MAX_LINEA];
    size_t largo = 0;

    for(size_t i = 0; alt[i] != '\0'; i++)
        if(!isspace((unsigned char)alt[i]))
            simbolos[largo++] = alt[i];
    simbolos[largo] = '\0';

    if(largo == 0)
        errorGramatica(numLinea, "Hay una alternativa vacia");

    if(strcmp(simbolos, "epsilon") == 0 || strcmp(simbolos, "\xCE\xB5") == 0){
        agregarProduccion(izq, "", 0);
        return;
    }

    for(size_t i = 0; i < largo; i++)
        if(!isprint((unsigned char)simbolos[i]) || simbolos[i] == '|')
            errorGramatica(numLinea, "el lado derecho tiene un simbolo no valido \n");

    agregarProduccion(izq, simbolos, largo);
}

void cGramatica(const char *nombre_archivo){
    FILE *f = fopen(nombre_archivo, "r");
    if(!f){
        fprintf(stderr, "No se encuentra el archivo %s\n", nombre_archivo);
        exit(1);
    }

    char buf[MAX_LINEA];
    size_t numLinea = 0;

    while(fgets(buf, sizeof(buf), f)){
        numLinea++;

        if(strchr(buf, '\n') == NULL && !feof(f))
            errorGramatica(numLinea, "la linea es demasiado larga");

        char *linea = limpiarLinea(buf);
        if(*linea == '\0')
            continue;

        char *flecha = strstr(linea, "->");
        if(!flecha)
            errorGramatica(numLinea, "falta el simbolo \"->\"");

        *flecha = '\0';
        char *izq = limpiarLinea(linea);
        char *der = flecha + 2;

        if(strlen(izq) != 1 || !isprint((unsigned char)izq[0]))
            errorGramatica(numLinea, "el lado izquierdo debe ser un solo simbolo");

        if(inicial == '\0')
            inicial = izq[0];

        char *inicio = der;
        while(1){
            char *barra = strchr(inicio, '|');
            if(barra)
                *barra = '\0';
            procesarAlternativa(izq[0], inicio, numLinea);
            if(!barra)
                break;
            inicio = barra + 1;
        }
    }
    fclose(f);

    if(cproducciones == 0){
        fprintf(stderr, "El archivo %s no tiene ninguna regla\n", nombre_archivo);
        exit(1);
    }
}

int esNoTerminal(char c){
    for(size_t i = 0; i < cproducciones; i++)
        if(producciones[i].izq == c)
            return 1;
    return 0;
}

void imprimirGramatica(void){
    printf("Gramatica leida (%zu producciones):\n", cproducciones);

    for(size_t i = 0; i < cproducciones; i++){
        int repetido = 0;
        for(size_t j = 0; j < i; j++)
            if(producciones[j].izq == producciones[i].izq){
                repetido = 1;
                break;
            }
        if(repetido)
            continue;

        printf("  %c ->", producciones[i].izq);
        int primera = 1;
        for(size_t j = i; j < cproducciones; j++){
            if(producciones[j].izq != producciones[i].izq)
                continue;
            printf(primera ? " %s" : " | %s", producciones[j].largo == 0 ? "epsilon" : producciones[j].der);
            primera = 0;
        }
        printf("\n");
    }

    printf("Simbolo inicial: %c\n", inicial);

    int visto[256] = {0};

    printf("No terminales:");
    for(size_t i = 0; i < cproducciones; i++){
        unsigned char c = (unsigned char)producciones[i].izq;
        if(!visto[c]){
            visto[c] = 1;
            printf(" %c", c);
        }
    }
    printf("\n");

    printf("Terminales:");
    for(size_t i = 0; i < cproducciones; i++)
        for(size_t j = 0; j < producciones[i].largo; j++){
            unsigned char c = (unsigned char)producciones[i].der[j];
            if(!visto[c] && !esNoTerminal((char)c)){
                visto[c] = 1;
                printf(" %c", c);
            }
        }
    printf("\n");
}

void fGramatica(void){
    for(size_t i = 0; i < cproducciones; i++)
        free(producciones[i].der);
    free(producciones);
    producciones = NULL;
    cproducciones = capproducciones = 0;
}

size_t randGrande(size_t max){
    unsigned long long r = (unsigned long long)rand() * ((unsigned long long)RAND_MAX + 1) + (unsigned long long)rand();
    return(size_t)(r % max);
}

size_t leerNumero(void){
    char linea[64];
    if(!fgets(linea, sizeof(linea), stdin)){
        fprintf(stderr, "\nNo hay entrada disponible\n");
        exit(1);
    }

    char *p = limpiarLinea(linea);
    if(*p == '\0')
        return 0;

    for(size_t i = 0; p[i] != '\0'; i++)
        if(!isdigit((unsigned char)p[i]))
            return 0;

    if(strlen(p) > 9)          
        return 0;

    return (size_t)strtoul(p, NULL, 10);
}

void pedirN(void){
    n = 0;
    while(n < 1 || n > MAX_IFS){
        printf("Numero de IFs (1 a %d): ", MAX_IFS);
        n = leerNumero();
        if(n < 1 || n > MAX_IFS)
            printf("El numero debe estar entre 1 y %d\n", MAX_IFS);
    }
}

int esNT[256];

void construirTablaNT(void){
    for(int i = 0; i < 256; i++)
        esNT[i] = 0;
    for(size_t i = 0; i < cproducciones; i++)
        esNT[(unsigned char)producciones[i].izq] = 1;
}

void iniciarForma(void){
    capForma = 64;
    forma = malloc(capForma);
    if(!forma){
        fprintf(stderr, "Error al reservar emoria para la forma sentencial \n");
        exit(1);
    }
    forma[0] = inicial;;
    forma[1] = '\0';
    largoForma = 1;
    pendientes = 1;
}

void asegurarCapacidad(size_t extra){
    size_t necesaria = largoForma + extra + 1;
    if(necesaria <= capForma)
        return;

    size_t nuevaCap = capForma;
    while(nuevaCap < necesaria)
        nuevaCap *= 2;

    char *nueva = realloc(forma, nuevaCap);
    if(!nueva){
        fprintf(stderr, "Error al ampliar la forma sentencial a %zu bytes\n", nuevaCap);
        exit(1);
    }
    forma = nueva;
    capForma = nuevaCap;
}

void sustituir(size_t pos, const char *der, size_t largo){
    if(pos >= largoForma || !esNT[(unsigned char)forma[pos]]){
        fprintf(stderr, "Error interno: en la posicion %zu no hay un terminal \n", pos);
        exit(1);
    }

    asegurarCapacidad(largo);

    memmove(forma + pos + largo, forma + pos + 1, largoForma - pos);
    memcpy(forma + pos, der, largo);
    largoForma = largoForma - 1 + largo;

    pendientes--;
    for(size_t i = 0; i < largo; i++)
        if(esNT[(unsigned char)der[i]])
            pendientes++;
}

void imprimirForma(void){
    for(size_t i = 0; i < largoForma; i++)
        putchar(forma[i] == MARCA_FIN ? '#' : forma[i]);
    printf("    largo %zu, pendientes %zu \n", largoForma, pendientes);
}

void fForma(void){
    free(forma);
    forma = NULL;
    largoForma = capForma = pendientes = 0;
}

size_t elegirNT(void){
    size_t k = randGrande(pendientes);

    for(size_t i = 0; i < largoForma; i++)
        if(esNT[(unsigned char)forma[i]]){
            if(k == 0)
                return i;
            k--;
        }
    fprintf(stderr, "Error interno: no se encontro el no terminal elegido \n");
    exit(1);
}

void aplicarRegla(size_t pos, char *regla, size_t tamRegla){
    char nt = forma[pos];

    size_t opciones[MAX_LINEA];
    size_t copciones = 0;
    for(size_t i = 0; i < cproducciones && copciones < MAX_LINEA; i++){
        if(producciones[i].izq != nt)
            continue;

        if(nt == inicial && producciones[i].largo == 0)
            continue;
        opciones[copciones++] = i;
    }
    if(nt == inicial && contIfs >= n){
        sustituir(pos, "", 0);
        snprintf(regla, tamRegla, "%c -> epsilon", nt);
        return;
    }

    if(copciones == 0){
        fprintf(stderr, "Error: el no terminal %c no tiene producciones que aplicar \n", nt);
        exit(1);
    }


    Produccion *p = &producciones[opciones[randGrande(copciones)]];

    if(nt == inicial){
        char conMarca[MAX_LINEA + 1];
        memcpy(conMarca, p->der, p->largo);
        conMarca[p->largo] = MARCA_FIN;
        sustituir(pos, conMarca, p->largo + 1);
        contIfs++;
    }else{
        sustituir(pos, p->der, p->largo);
    }
    snprintf(regla, tamRegla, "%c ->%s", nt, p->largo == 0 ? "epsilon" : p->der);
}

size_t escribirPaso(FILE *f, size_t numPaso, const char *regla){
    size_t k = (pendientes > 0) ? randGrande(pendientes) : 0;
    size_t siguiente = largoForma;
    int encontrado = 0;

    if(capSalida < largoForma + 1){
        size_t nuevaCap = (capSalida == 0) ? 64 : capSalida;
        while(nuevaCap < largoForma + 1)
            nuevaCap *= 2;
        char *nuevo = realloc(salida, nuevaCap);
        if(!nuevo){
            fprintf(stderr, "Error al reservar memoria para el buffer de salida\n");
            exit(1);
        }
        salida = nuevo;
        capSalida = nuevaCap;
    }

    size_t j = 0;
    for(size_t i = 0; i < largoForma; i++){
        char c = forma[i];
        if(c == MARCA_FIN)
            continue;
        salida[j++] = c;

        if(!encontrado && esNT[(unsigned char)c]){
            if(k == 0){
                siguiente = i;
                encontrado = 1;
            }else{
                k--;
            }
        }
    }
    salida[j++] = '\n';

    fprintf(f, "Paso %6zu: %-14s ", numPaso, regla);
    if(fwrite(salida, 1, j, f) != j || ferror(f)){
        fprintf(stderr, "\nError al escribir en %s (disco lleno?)\n", ARCHIVO_DERIVACIONES);
        exit(1);
    }

    if(pendientes > 0 && !encontrado){
        fprintf(stderr, "Error interno, no se encontro el no terminal elegifo \n");
        exit(1);
    }
    return siguiente;
}

void mostrarAvance(size_t numPaso){
    printf("\r Paso %zu | If's %zu de %zu | largo de la cadena %zu ", numPaso, contIfs, n, largoForma);
    fflush(stdout);
}

size_t derivar(void){
    FILE *f = fopen(ARCHIVO_DERIVACIONES, "wb");
    if(!f){
        fprintf(stderr, "No se pudo crear el archivo %s\n", ARCHIVO_DERIVACIONES);
        exit(1);
    }
    setvbuf(f, NULL, _IOFBF, 1 << 20);

    iniciarForma();
    contIfs = 0;

    char regla[MAX_LINEA + 16];
    size_t numPaso = 0;
    size_t pos = escribirPaso(f, numPaso, "");

    while(pendientes > 0){
        aplicarRegla(pos, regla, sizeof(regla));
        numPaso++;
        pos = escribirPaso(f, numPaso, regla);

        if(numPaso % AVANCE_CADA == 0)
            mostrarAvance(numPaso);
    }
    mostrarAvance(numPaso);
    printf("\n");

    if(fclose(f) != 0){
        fprintf(stderr, "Error al cerrar %s (disco lleno?)\n", ARCHIVO_DERIVACIONES);
        exit(1);
    }

    free(salida);
    salida = NULL;
    capSalida = 0;
    return numPaso;
}

void escribirSangria(FILE *f, size_t nivel){
    static const char espacios[] = 
        "                                           "
        "                                           ";
    size_t total = nivel * ESPACIOS_POR_NIVEL;
    size_t bloque = sizeof(espacios) - 1;

    while(total > 0){
        size_t ahora = (total < bloque) ? total : bloque;
        fwrite(espacios, 1, ahora, f);
        total -= ahora;
    }
}

int generarPseudocodigo(void){
    FILE *f = fopen(ARCHIVO_PSEUDOCODIGO, "w");
    if(!f){
        fprintf(stderr, "No se pudo crear el archivo %s\n", ARCHIVO_PSEUDOCODIGO);
        exit(1);
    }
    setvbuf(f, NULL, _IOFBF, 1 << 20);

    size_t nivel = 0;
    nivelMaximo = 0;

    for(size_t i = 0; i < largoForma; i++){
        char c = forma[i];

        switch(c){
            case 'i':
                escribirSangria(f, nivel);
                fputs("if ", f);
                break;

            case 'C':
                fputs("C", f);
                break;

            case 't':
                fputs(" then\n", f);
                nivel++;
                if(nivel > nivelMaximo)
                    nivelMaximo = nivel;
                break;

            case ';':
                break;

            case 'e':
                if(nivel == 0){
                    fprintf(stderr, "Error: else sin if en la posicion %zu\n", i);
                    exit(1);
                }
                escribirSangria(f, nivel - 1);
                fputs("else\n", f);
                break;

            case MARCA_FIN:
                if(nivel == 0){
                    fprintf(stderr, "Error: end if sin if en la posicion %zu\n", i);
                    exit(1);
                }
                nivel--;
                escribirSangria(f, nivel);
                fputs("end if\n", f);
                break;

            default:
                fprintf(stderr, "Error: simbolo '%c' sin traduccion en la posicion %zu\n", c, i);
                exit(1);
        }
    }

    if(ferror(f) || fclose(f) != 0){
        fprintf(stderr, "Error al escribir %s (disco lleno?)\n", ARCHIVO_PSEUDOCODIGO);
        exit(1);
    }
    return nivel == 0;
}

int verificar(int balanceado){
    size_t ies = 0, marcas = 0, nts = 0;

    for(size_t i = 0; i < largoForma; i++){
        char c = forma[i];
        if(c == 'i')
            ies++;
        else if(c == MARCA_FIN)
            marcas++;
        else if(esNT[(unsigned char)c])
            nts++;
    }
    int ok = (nts == 0 && ies == n && marcas == n && balanceado);

    printf("Verificacion:\n");
    printf("  No terminales restantes: %zu\n", nts);
    printf("  IFs generados: %zu de %zu\n", ies, n);
    printf("  Cierres end if: %zu de %zu\n", marcas, n);
    printf("  Pseudocodigo balanceado: %s\n", balanceado ? "si" : "no");
    printf("Resultado: %s\n", ok ? "Cprrecto" : "Hay error");

    return ok;
}

int main(int argc, char *argv[]){
    if(argc != 2){
        fprintf(stderr, "Uso: %s <archivo.txt>\n", argv[0]);
        return 1;
    }

    srand((unsigned)time(NULL));

    cGramatica(argv[1]);
    construirTablaNT();
    imprimirGramatica();

    pedirN();

    printf("Derivando\n");
    clock_t inicio = clock();
    size_t pasos = derivar();
    double segundos = (double)(clock() - inicio) / CLOCKS_PER_SEC;

    printf("Derivaciones en %s (%zu pasos, %.2f s) \n", ARCHIVO_DERIVACIONES, pasos, segundos);

    int balanceado = generarPseudocodigo();
    printf("Pseudocodigo escrito en %s \n", ARCHIVO_PSEUDOCODIGO);
    printf("Anidamiento maximo: %zu \n", nivelMaximo);

    int ok = verificar(balanceado);

    fForma();
    fGramatica();
    return 0;
}