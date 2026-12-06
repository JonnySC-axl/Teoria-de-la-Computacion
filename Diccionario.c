#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include "raylib.h"

#define MAX_PALABRAS 16
#define MAX_LARGO_PALABRA 32
#define ARCHIVO_PALABRAS "palabras.txt"
#define MAX_LETRAS 26

#define MAX_COLUMNAS (MAX_LETRAS + 1)
#define MAX_DESTINOS (MAX_PALABRAS + 1)
#define ARCHIVO_NFA "nfa.txt"

#define ARCHIVO_CONVERSION "conversion.txt"

#define MAX_NOMBRE_ARCHIVO 260

#define CAPACIDAD_INICIAL 64
#define MAX_NOMBRE_SALIDA (MAX_NOMBRE_ARCHIVO + 32)

#define VENTANA_ANCHO 1280
#define VENTANA_ALTO 720
#define ZONA_DFA_ALTO 470
#define MARGEN_IZQ 100
#define MARGEN_DER 110
#define MARGEN_ARRIBA 40
#define MARGEN_ABAJO 45
#define RADIO_ESTADO 16
#define MAX_ESTADOS_VISTA (1 + MAX_PALABRAS * MAX_LARGO_PALABRA)

#define COLOR_ACTUAL    (Color){ 255, 190,  60, 255 }   
#define COLOR_ANTERIOR  (Color){ 255, 228, 170, 255 }   
#define COLOR_TRANSICION (Color){ 230, 120,   0, 255 }  
#define COLOR_REGRESO   (Color){ 150,  60, 200, 255 }   
#define COLOR_FINAL     (Color){  40, 170,  70, 255 }   
#define TIEMPO_PARPADEO 0.8f                            
#define CARACTERES_CONTEXTO 45 

static const char *PALABRAS_POR_DEFECTO[] = {
    "explosivo", "muerte", "masacre", "armas", "asesinar", "odio", "venganza", "ataque"
};

static const int VELOCIDADES[] = { 1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 5000 }; 

#define N_VELOCIDADES (int)(sizeof VELOCIDADES / sizeof VELOCIDADES[0])

#define N_POR_DEFECTO (int)(sizeof PALABRAS_POR_DEFECTO / sizeof PALABRAS_POR_DEFECTO[0])

typedef struct{
    char texto[MAX_PALABRAS][MAX_LARGO_PALABRA];
    int largo[MAX_PALABRAS];
    int n;
} Palabras;

typedef struct {
    char letras[MAX_LETRAS + 1];
    int nletras;
    int otro;
    int ncolumnas;
    int columna[256];
}Alfabeto;

typedef struct{
    int destinos[MAX_COLUMNAS][MAX_DESTINOS];
    int conteo[MAX_COLUMNAS];
}Transiciones;

typedef struct{
    int nestados;
    int ncolumnas;
    int inicial;
    Transiciones *tabla;
    int *palabraDe;
    int inicioPalabra[MAX_PALABRAS];
    int nfinales;
}NFA;

typedef struct{
    int nestados;
    int maxEstados;
    int ncolumnas;
    int inicial;
    int (*trans)[MAX_COLUMNAS];
    int **subconj;
    int *tamanio;
    int *palabraDe;
    int nfinales;
    char (*prefijo)[MAX_LARGO_PALABRA];
}DFA;

typedef enum{
    ARCH_SALIR = 0,
    ARCH_TXT = 1,
    ARCH_HTML = 2
}TipoArchivo;

typedef struct{
    char *datos;
    long largo;
    long lineas;
    char nombre[MAX_NOMBRE_ARCHIVO];
    TipoArchivo tipo;
}Texto;

typedef struct{
    int palabra;
    long linea;
    long columna;
}Ocurrencia;

typedef struct{
    int bytes;
    char original[5];
    char simbolo;
    int normalizado;
}Caracter;

typedef struct{
    const Texto *texto;

    long indice;
    long linea;
    long columna;

    int estado;
    int estadoAnterior;

    int modoHTML;
    int dentroEtiqueta;

    int npalabras;
    long contador[MAX_PALABRAS];
    Ocurrencia *ocurrencias;
    long nocurrencias;
    long capacidad;

    FILE *historia;
    char nombreHistoria[MAX_NOMBRE_SALIDA];

    int terminado;

    long caracteres;
    Caracter ultimo;
    long ultimaLinea;
    long ultimaColumna;
    int ultimaEnEtiqueta;
    int ultimaPalabra;
}Recorrido;

typedef struct{
    int nestados;
    float x[MAX_ESTADOS_VISTA];
    float y[MAX_ESTADOS_VISTA];
    int padre[MAX_ESTADOS_VISTA];
    char letra[MAX_ESTADOS_VISTA];
    int prof[MAX_ESTADOS_VISTA];
    int nrenglones;
}Vista;

typedef struct{
    int nivel;
    float acumulador;
    int pausa;
    int pausaAuto;
    float parpadeo;
    int estadoFinal;
    int palabraFinal;
}Animacion;

int normalizarPalabras(char *pal){
    if(pal[0] == '\0')
        return 0;
    for(int i = 0; pal[i]; i++){
        pal[i] = (char) tolower((unsigned char) pal[i]);
        if(pal[i] < 'a' || pal[i] > 'z')
            return 0;
    }
    return 1;
}

int existePalabra(const Palabras *p, const char *pal){
    for(int i = 0; i < p->n; i++)
        if(strcmp(p->texto[i], pal) == 0)
            return 1;
    return 0;
}

int agregarPalabra(Palabras *p, const char *original){
    char pal[64];

    if(strlen(original) >= MAX_LARGO_PALABRA){
        printf("'%s' es demasiado larga, se descarta \n", original);
        return 0;
    }
    if(p->n == MAX_PALABRAS){
        printf("Se alcanzo el macximo de %d palabras, se descarta '%s' \n", MAX_PALABRAS, original);
        return 0;
    }

    strcpy(pal, original);
    if(!normalizarPalabras(pal)){
        printf("'%s' tiene caracteres que no son letras a - z, se descarta \n", original);
        return 0;
    }
    if(existePalabra(p, pal)){
        printf("'%s' esta repetida, se descarta \n", pal);
        return 0;
    }

    strcpy(p->texto[p->n], pal);
    p->largo[p->n] = (int) strlen(pal);
    p->n++;
    return 1;
}

void palabrasPorDefecto(Palabras *p){
    p->n = 0;
    for(int i = 0; i < N_POR_DEFECTO; i++)
        agregarPalabra(p, PALABRAS_POR_DEFECTO[i]);
}

int cargarPalabras(Palabras *p, const char *nombre){
    p->n = 0;

    FILE *f = fopen(nombre, "r");
    if(f == NULL){
        printf("No se encontro %s, se usa la lista fija \n", nombre);
        palabrasPorDefecto(p);
        return p->n;
    }

    char buf[64];
    while(fscanf(f, "%63s", buf) == 1)
        agregarPalabra(p, buf);
    fclose(f);

    if(p->n == 0){
        printf("%s no tinee palabras validas, se usa la lista fija \n", nombre);
        palabrasPorDefecto(p);
    }
    return p->n;
}

void imprimirPalabras(const Palabras *p){
    printf("Palabras reservadas (%d): \n", p->n);
    for(int i = 0; i < p->n; i++)
        printf(" %2d) %-12s (%d letras) \n", i + 1, p->texto[i], p->largo[i]);
}

void construirAlfabeto(Alfabeto *a, const Palabras *p){
    int usada[MAX_LETRAS] = {0};

    for(int i = 0; i < p->n; i++)
        for(int j = 0; j < p->largo[i]; j++)
            usada[p->texto[i][j] - 'a'] = 1;

    a->nletras = 0;
    for(int k = 0; k < MAX_LETRAS; k++)
        if(usada[k])
            a->letras[a->nletras++] = (char)('a' + k);
    a->letras[a->nletras] = '\0';

    a->otro = a->nletras;
    a->ncolumnas = a->nletras + 1;

    for(int c = 0; c < 256; c++)
        a->columna[c] = a->otro;

    for(int k = 0; k < a->nletras; k++){
        char minus = a->letras[k];
        char mayus = (char) toupper((unsigned char) minus);
        a->columna[(unsigned char) minus] = k;
        a->columna[(unsigned char) mayus] = k;
    }
}

int columnaDe(const Alfabeto *a, char c){
    return a->columna[(unsigned char) c];
}

void imprimirAlfabeto(const Alfabeto *a, FILE *f){
    fprintf(f, "Alfabeto (%d letras + otro = %d columnas): \n", a->nletras, a->ncolumnas);
    for(int k = 0; k < a->nletras; k++)
        fprintf(f, " col %2d: '%c' \n", k, a->letras[k]);
    
    fprintf(f, " col %2d: Otro (cualquier otro caracter) \n", a->otro);
}

int agregarTransicion(NFA *a, int origen, int col, int destino){
    Transiciones *t = &a->tabla[origen];

    for(int i = 0; i < t->conteo[col]; i++)
        if(t->destinos[col][i] == destino)
            return 1;
    
    if(t->conteo[col] == MAX_DESTINOS){
        printf("q%d con la columna %d ya tiene %d destinos \n", origen, col, MAX_DESTINOS);
        return 0;
    }
    t->destinos[col][t->conteo[col]++] = destino;
    return 1;
}

int construccionNFA(NFA *a, const Palabras *p, const Alfabeto *alf){
    memset(a, 0, sizeof *a);

    a->nestados = 1;
    for(int i = 0; i < p->n; i++)
        a->nestados += p->largo[i];
    
    a->ncolumnas = alf->ncolumnas;
    a->inicial = 0;

    a->tabla = calloc(a->nestados, sizeof(Transiciones));
    a->palabraDe = malloc(a->nestados * sizeof(int));
    if(a->tabla == NULL || a->palabraDe == NULL){
        printf("Sin memoria para el NFA");
        free(a->tabla);
        free(a->palabraDe);
        a->tabla = NULL;
        a->palabraDe = NULL;
        return 0;
    }
    for(int j = 0; j < a->nestados; j++)
        a->palabraDe[j] = -1;

    for(int k = 0; k < a->ncolumnas; k++)
        agregarTransicion(a, a->inicial, k, a->inicial);

    int siguiente = 1;
    for(int i = 0; i < p->n; i++){
        a->inicioPalabra[i] = siguiente;

        int anterior = a->inicial;
        for(int j = 0; j < p->largo[i]; j++){
            int col = columnaDe(alf, p->texto[i][j]);
            if(!agregarTransicion(a, anterior, col, siguiente))
                return 0;
            anterior = siguiente;
            siguiente++;
        }
        a->palabraDe[anterior] = i;
        a->nfinales++;
    }
    return 1;
}

void textoConjunto(const int *lista, int n, char *buf, int tam){
    if(n == 0){
        snprintf(buf, tam, "-");
        return;
    }
    int pos = snprintf(buf, tam, "{");
    for(int x = 0; x < n && pos < tam; x++)
        pos += snprintf(buf + pos, tam - pos, x ? ",q%d" : "q%d", lista[x]);
    if(pos < tam)
        snprintf(buf + pos, tam - pos, "}");
}

void imprimirNFA(const NFA *a, const Alfabeto *alf, const Palabras *p, FILE *f){
    char buf[256];

    fprintf(f, "NFA: %d estados, %d columnas, %d estados finales \n\n", a->nestados, a->ncolumnas, a->nfinales);

    fprintf(f, "Estados por palabra: \n");
    fprintf(f, "q0 = estado inicial \n");
    for(int i = 0; i < p->n; i++){
        int ini = a->inicioPalabra[i];
        int fin = ini + p->largo[i] - 1;
        fprintf(f, " %-10s q%d (final: q%d) \n", p->texto[i], ini, fin, fin);
    }
    fprintf(f, "\n");

    int ancho = 5; 
    for(int e = 0; e < a->nestados; e++)
        for(int c = 0; c < a->ncolumnas; c++){
            textoConjunto(a->tabla[e].destinos[c], a->tabla[e].conteo[c], buf, sizeof buf);
            int len = (int) strlen(buf);
            if(len > ancho)
                ancho = len;
        }

    fprintf(f, "Tabla de Transiciones del NFA: \n");
    fprintf(f, "%-6s", "");
    for(int c = 0; c < a->ncolumnas; c++){
        if(c == alf->otro)
            fprintf(f, "%-*s", ancho, "otro");
        else{
            char letra[2] = { alf->letras[c], '\0' };
            fprintf(f, "%-*s", ancho, letra);
        }
    }
    fprintf(f, "\n");

    for(int e = 0; e < a->nestados; e++){
        char marca = ' ';
        if(e == a->inicial)
            marca = '>';
        else if(a->palabraDe[e] != -1)
            marca = '*';

        char nombre[16];
        snprintf(nombre, sizeof nombre, "q%d", e);
        fprintf(f, "%c%-5s", marca, nombre);

        for(int c = 0; c < a->ncolumnas; c++){
            textoConjunto(a->tabla[e].destinos[c], a->tabla[e].conteo[c], buf, sizeof buf);
            fprintf(f, " %-*s", ancho, buf);
        }
        if(a->palabraDe[e] != -1)
            fprintf(f, " <- %s", p->texto[a->palabraDe[e]]);
        fprintf(f, "\n");
    }
}

void liberarNFA(NFA *a){
    free(a->tabla);
    free(a->palabraDe);
    a->tabla = NULL;
    a->palabraDe = NULL;
}

void mover(const NFA *nfa, const int *conj, int n, int col, int *dest, int *ndest){
    *ndest = 0;

    for(int i = 0; i < n; i++){
        const Transiciones *t = &nfa->tabla[conj[i]];
        for(int j = 0; j < t->conteo[col]; j++){
            int d = t->destinos[col][j];

            int existe = 0;
            for(int k = 0; k < *ndest; k++)
                if(dest[k] == d){
                    existe = 1;
                    break;
                }
                if(!existe)
                    dest[(*ndest)++] = d;
        }
    }
}

int subconjuntosIguales(const int *a, int na, const int *b, int nb){
    if(na != nb)
        return 0;
    for(int i = 0; i < na; i++){
        int enc = 0;
        for(int j = 0; j < nb; j++)
            if(a[i] == b[j]){
                enc = 1;
                break;
            }
        if(!enc)
            return 0;
    }
    return 1;
}

void ordenarSubconjunto(int *conj, int n){
    for(int i = 1; i < n; i++){
        int valor = conj[i];
        int j = i - 1;
        while(j >= 0 && conj[j] > valor){
            conj[j + 1] = conj[j];
            j--;
        }
        conj[j + 1] = valor;
    }
}

int buscarSubconjunto(const DFA *d, const int *conj, int n){
    for(int i = 0; i < d->nestados; i++)
        if(subconjuntosIguales(d->subconj[i], d->tamanio[i], conj, n))
            return i;
    return -1;
}

int nuevoEstadoDFA(DFA *d, const int *conj, int n){
    if(d->nestados == d->maxEstados){
        printf("Se supero el maximo de %d estados del DFA \n", d->maxEstados);
        return -1;
    }
    int id = d->nestados++;
    memcpy(d->subconj[id], conj, n * sizeof(int));
    d->tamanio[id] = n;
    return id;
}

void liberarDFA(DFA *d){
    if(d->subconj != NULL)
        for(int i = 0; i < d->maxEstados; i++)
            free(d->subconj[i]);
    free(d->subconj);
    free(d->trans);
    free(d->tamanio);
    free(d->prefijo);
    free(d->palabraDe);
    d->subconj = NULL;
    d->trans = NULL;
    d->tamanio = NULL;
    d->palabraDe = NULL;
    d->prefijo = NULL;
}

int construirDFA(DFA *d, const NFA *nfa){
    memset(d, 0, sizeof *d);
    d->maxEstados = nfa->nestados;
    d->ncolumnas = nfa->ncolumnas;
    d->inicial = 0;

    d->trans = calloc(d->maxEstados, sizeof *d->trans);
    d->subconj = calloc(d->maxEstados, sizeof *d->subconj);
    d->tamanio = calloc(d->maxEstados, sizeof *d->tamanio);
    d->palabraDe = calloc(d->maxEstados, sizeof *d->palabraDe);
    if(d->trans == NULL || d->subconj == NULL || d->tamanio == NULL || d->palabraDe == NULL){
        printf("Sin memoria para el DFA \n");
        liberarDFA(d);
        return 0;
    }
    for(int i = 0; i < d->maxEstados; i++){
        d->subconj[i] = malloc(nfa->nestados * sizeof(int));
        if(d->subconj[i] == NULL){
            printf("Sin memoria para los subconjuntos \n");
            liberarDFA(d);
            return 0;
        }
    }

    int *cola = malloc(d->maxEstados * sizeof(int));
    int *dest = malloc(nfa->nestados * sizeof(int));
    if(cola == NULL || dest == NULL){
        printf("Sin memoria para la contruccion \n");
        free(cola);
        free(dest);
        liberarDFA(d);
        return 0;
    }
    int inicial[1] = { nfa->inicial};
    nuevoEstadoDFA(d, inicial, 1);

    int frente = 0, fin = 0;
    cola[fin++] = 0;

    while(frente < fin){
        int actual = cola[frente++];

        for(int col = 0; col < d->ncolumnas; col++){
            int ndest;
            mover(nfa, d->subconj[actual], d->tamanio[actual], col, dest, &ndest);

            if(ndest == 0){
                d->trans[actual][col] = -1;
                continue;
            }
            ordenarSubconjunto(dest, ndest);
            int destino = buscarSubconjunto(d, dest, ndest);
            if(destino == -1){
                destino = nuevoEstadoDFA(d, dest, ndest);
                if(destino == -1){
                    free(cola);
                    free(dest);
                    liberarDFA(d);
                    return 0;
                }
                cola[fin++] = destino;
            }
            d->trans[actual][col] = destino;
        }
    }
    free(cola);
    free(dest);
    return 1;
}

void marcarFinales(DFA *d, const NFA *nfa){
    d->nfinales = 0;
    for(int i = 0; i < d->nestados; i++){
        d->palabraDe[i] = -1;
        for(int j = 0; j < d->tamanio[i]; j++){
            int q = d->subconj[i][j];
            if(nfa->palabraDe[q] != -1){
                d->palabraDe[i] = nfa->palabraDe[q];
                d->nfinales++;
                break;
            }
        }
    }
}

void nombreEstado(int indx, char *buf){
    if(indx < 26){
        buf[0] = (char)('A' + indx);
        buf[1] = '\0';
    } else {
        buf[0] = (char)('A' + (indx / 26) - 1);
        buf[1] = (char)('A' + (indx % 26));
        buf[2] = '\0';
    }
}

void probarCadena(const DFA *d, const Alfabeto *alf, const Palabras *p, const char *cad){
    char nom[4], buf[256];
    int e = d->inicial;

    nombreEstado(e, nom);
    textoConjunto(d->subconj[e], d->tamanio[e], buf, sizeof buf);
    printf("Prueb con \"%s\": \n Inicio     ->%-3s %s \n", cad, nom, buf);

    for(int i = 0; cad[i]; i++){
        e = d->trans[e][columnaDe(alf, cad[i])];
        nombreEstado(e, nom);
        textoConjunto(d->subconj[e], d->tamanio[e], buf, sizeof buf);
        printf(" '%c'       -> %-3s %-22s", cad[i], nom, buf);
        printf("\n");
    }
}

int etiquetarEstados(DFA *d, const NFA *nfa, const Palabras *p){
    d->prefijo = calloc(d->maxEstados, sizeof *d->prefijo);
    if(d->prefijo == NULL){
        printf("Sin memoria para los prefijos \n");
        return 0;
    }

    for(int i = 0; i < d->nestados; i++){
        int mejorPalabra = -1, mejorProf = 0;

        for(int j = 0; j < d->tamanio[i]; j++){
            int q = d->subconj[i][j];
            if(q == nfa->inicial)
                continue;

            for(int w = 0; w < p->n; w++){
                int ini = nfa->inicioPalabra[w];
                if(q >= ini &&q < ini + p->largo[w]){
                    int prof = q - ini + 1;
                    if(prof > mejorProf){
                        mejorProf = prof;
                        mejorPalabra = w;
                    }
                    break;
                }
            }
        }
        if(mejorPalabra != -1)
            memcpy(d->prefijo[i], p->texto[mejorPalabra], mejorProf);
        d->prefijo[i][mejorProf] = '\0';
    }
    return 1;
}

void nombreColumna(const Alfabeto *alf, int col, char *buf){
    if(col == alf->otro)
        strcpy(buf, "otro");
    else{
        buf[0] = alf->letras[col];
        buf[1] = '\0';
    }
}

void imprimirProceso(FILE *f, const DFA *d, const Alfabeto *alf){
    char nom[4], nomDest[4], col[8], conj[256];
    int siguienteNuevo = 1;

    fprintf(f, "Inicio: A = {q0} \n\n");

    for(int i = 0; i < d->nestados; i++){
        nombreEstado(i, nom);
        textoConjunto(d->subconj[i], d->tamanio[i], conj, sizeof conj);
        fprintf(f, "Procesando %s = %s \"%s\" \n", nom, conj, d->prefijo[i]);

        char existentes[512] = "";
        char resto[256] = "";
        int pe = 0, pr = 0;

        for(int c = 0; c < d->ncolumnas; c++){
            int dst = d->trans[i][c];
            nombreColumna(alf, c, col);

            if(dst < 0)
                continue;

            nombreEstado(dst, nomDest);

            if(dst == siguienteNuevo){
                textoConjunto(d->subconj[dst], d->tamanio[dst], conj, sizeof conj);
                fprintf(f, "    %-4s -> %-26s = %-3s \"%s\" \n", col, conj, nomDest, d->prefijo[dst]);
                siguienteNuevo++;
            }
            else if(dst == d->inicial){
                pr += snprintf(resto + pr, sizeof resto - pr, pr ? ", %s" : "%s", col);
            } else {
                pe += snprintf(existentes + pe, sizeof existentes - pe, pe ? ", %s -> %s" : "%s -> %s", col, nomDest);
            }
        }
        if(pe > 0)
            fprintf(f, "    %s \n", existentes);
        if(pr > 0)
            fprintf(f, "    resto (%s) -> A \n", resto);
        fprintf(f, "\n");
    }
}

void imprimirSubconjuntos(FILE *f, const DFA *d){
    char nom[4], conj[256];
    for(int i = 0; i < d->nestados; i++){
        nombreEstado(i, nom);
        textoConjunto(d->subconj[i], d->tamanio[i], conj, sizeof conj);
        fprintf(f, "    %-3s = %-28s \"%s\"%s \n", nom, conj, d->prefijo[i], d->palabraDe[i] != -1 ? "  *" : " ");
    }
}

void imprimirTablaDFA(FILE *f, const DFA *d, const Alfabeto *alf, const Palabras *p){
    char nom[4], col[256];

    fprintf(f, "%-5s", "");
    for(int c = 0; c < d->ncolumnas; c++){
        nombreColumna(alf, c, col);
        fprintf(f, "  %-3s", col);;
    }
    fprintf(f, "    prefijo \n");

    for(int i = 0; i < d->nestados; i++){
        char marca = ' ';
        if(i == d->inicial)
            marca = '>';
        else if(d->palabraDe[i] != -1)
            marca = '*';

        nombreEstado(i, nom);
        fprintf(f, "%c%-4s", marca, nom);

        for(int c = 0; c < d->ncolumnas; c++){
            if(d->trans[i][c] < 0)
                fprintf(f, " %-3s", "-");
            else{
                nombreEstado(d->trans[i][c], nom);
                fprintf(f, " %-3s", nom);
            }
        }
        
        fprintf(f, " \"%s\"", d->prefijo[i]);
        if(d->palabraDe[i] != -1)
            fprintf(f, "    <- %s", p->texto[d->palabraDe[i]]);
        fprintf(f, "\n");
    }
    fprintf(f, "\n Estado inicial * estado final \n");
}

void imprimirFinalesDFA(FILE *f, const DFA *d, const NFA *nfa, const Palabras *p){
    char nom[4], conj[256];

    for(int i = 0; i < d->nestados; i++)
        if(d->palabraDe[i] != -1){
            nombreEstado(i, nom);
            textoConjunto(d->subconj[i], d->tamanio[i], conj, sizeof conj);
            fprintf(f, "    %-3s %-26s \"%s\"  <- %s \n", nom, conj, d->prefijo[i], p->texto[d->palabraDe[i]]);
        }

    fprintf(f, "\n");
}

void tituloSeccion(FILE *f, int num, const char *titulo){
    fprintf(f, " %d. %s \n", num, titulo);
}

int guardarConversion(const char *nombre, const Palabras *p, const Alfabeto *alf, const NFA *nfa, const DFA *d){
    FILE *f = fopen(nombre, "w");
    if(f == NULL){
        printf("No se pudo crear %s", nombre);
        return 0;
    }

    fprintf(f, "Conversion NFA -> DFA \n");

    tituloSeccion(f, 1, "Palabras Reservadas");
    for(int i = 0; i < p->n; i++)
        fprintf(f, " %2d) %-12s (%d letras) \n", i + 1, p->texto[i], p->largo[i]);

    tituloSeccion(f, 2, "Alfabeto");
    imprimirAlfabeto(alf, f);

    tituloSeccion(f, 3, "NFA");
    imprimirNFA(nfa, alf, p, f);

    tituloSeccion(f, 4, "Proceso de conversion");
    imprimirProceso(f, d, alf);

    tituloSeccion(f, 5, "Subconjuntos");
    imprimirSubconjuntos(f, d);

    tituloSeccion(f, 6, "Taba de Transiociones del DFA ");
    imprimirTablaDFA(f, d, alf, p);

    tituloSeccion(f, 7, "Edos finales");
    imprimirFinalesDFA(f, d, nfa, p);

    fclose(f);
    return 1;
}

void limpiarBuffer(void){
    int c; 
    while((c = getchar()) != '\n' && c != EOF);
}

int leerLinea(char *buf, int tam){
    if(fgets(buf, tam, stdin) == NULL)
        return 0;

    char *salto = strchr(buf, '\n');
    if(salto != NULL)
        *salto = '\0';
    else
        limpiarBuffer();

    int n = (int) strlen(buf);
    if(n > 0 && buf[n - 1] == '\r')
        buf[n - 1] = '\0';
    return 1;
}

void limpiarNombre(char *nombre){
    int ini = 0, fin = (int) strlen(nombre);

    while(ini < fin && (nombre[ini] == ' ' || nombre[ini] == '\t'))
        ini++;
    while(fin > ini && (nombre[fin - 1] == ' ' || nombre[fin - 1] == '\t'))
        fin--;

    if(fin - ini >= 2 && nombre[ini] == '"' && nombre[fin - 1] == '"'){
        ini++;
        fin--;
    }
    memmove(nombre, nombre + ini, fin - ini);
    nombre[fin - ini] = '\0';
}

TipoArchivo menuArchivos(char *nombre, int tam){
    char linea[64];

    while(1){
        printf("Elige el tipo de archivo: \n");
        printf("1.) Archivo txt \n");
        printf("2.) Archivo html \n");
        printf("0.) Salir \n");
        printf("Opcion: \n");

        if(!leerLinea(linea, sizeof linea))
            return ARCH_SALIR;

        int opcion;
        int sobra;
        if(sscanf(linea, "%d %c", &opcion, &sobra) != 1 || opcion < ARCH_SALIR || opcion > ARCH_HTML){
            printf("Opcion invalida \n");
            continue;
        }
        if(opcion == ARCH_SALIR)
            return ARCH_SALIR;

        printf("Nombre del archivo %s: ", opcion == ARCH_TXT ? ".txt" : ".html");
        if(!leerLinea(nombre, tam))
            return ARCH_SALIR;
        limpiarNombre(nombre);

        if(nombre[0] == '\0'){
            printf("No hay ningun nombre \n");
            continue;
        }
        return (TipoArchivo) opcion;
    }
}

int quitarBOM(Texto *t){
    unsigned char *b = (unsigned char *) t->datos;
    
    if(t->largo >= 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF){
        memmove(t->datos, t->datos + 3, t->largo - 3 + 1);
        t->largo -= 3;
        return 1;
    } 
    return 0;
}

long contarLineas(const Texto *t){
    long n = 0;
    for(int i = 0; i < t->largo; i++)
        if(t->datos[i] == '\n')
            n++;
    if(t->largo > 0 && t->datos[t->largo - 1] != '\n')
        n++;
    return n;
}

void liberarTexto(Texto *t){
    free(t->datos);
    t->datos = NULL;
    t->largo = 0;
    t->lineas = 0;
}

int cargarTexto(Texto *t, const char *nombre, TipoArchivo tipo){
    memset(t, 0, sizeof *t);
    snprintf(t->nombre, sizeof t->nombre, "%s", nombre);
    t->tipo = tipo;

    FILE *f = fopen(nombre, "rb");
    if(f == NULL){
        printf("No se pudo abrir %s \n", nombre);
        return 0;
    }

    if(fseek(f, 0, SEEK_END) != 0){
        printf("No se pudo leer el tamanio de %s \n", nombre);
        fclose(f);
        return 0;
    }
    long largo = ftell(f);
    rewind(f);

    if(largo < 0){
        printf("no se pudo leer el tamanio de %s \n", nombre);
        fclose(f);
        return 0;
    }
    if(largo == 0){
        printf("%s esta vacio \n", nombre);
        fclose(f);
        return 0;
    }

    t->datos = malloc(largo + 1);
    if(t->datos == NULL){
        printf("Sin memoria para cargar %s (%ld bytes) \n", nombre, largo);
        fclose(f);
        return 0;
    }

    size_t leidos = fread(t->datos, 1, (size_t) largo, f);
    fclose(f);

    if(leidos != (size_t) largo){
        printf("Error al leer %s \n", nombre);
        liberarTexto(t);
        return 0;
    }

    t->datos[largo] = '\0';
    t->largo = largo;

    if(quitarBOM(t))
        printf("Se quito el BOM de UTF-8 al inicio del archivo \n");

    if(t->largo == 0){
        printf("%s Solo contiene el BOM, no hay texto \n", nombre);
        return 0;
    }

    t->lineas = contarLineas(t);
    return 1;
}

void nombreSalida(const char *prefijo, const char *archivo, char *buf, int tam){
    const char *base = archivo;
    for(const char *c = archivo; *c; c++)
        if(*c == '\\' || *c == '/')
            base = c + 1;
            
    char limpio[MAX_NOMBRE_ARCHIVO];
    snprintf(limpio, sizeof limpio, "%s", base);
    char *punto = strrchr(limpio, '.');
    if(punto != NULL)
        *punto = '_';

    snprintf(buf, tam, "%s%s.txt", prefijo, limpio);
}

void liberarRecorrido(Recorrido *r){
    if(r->historia != NULL){
        fclose(r->historia);
        r->historia = NULL;
    }

    free(r->ocurrencias);
    r->ocurrencias = NULL;
    r->nocurrencias = 0;
    r->capacidad = 0;
    r->texto = NULL;
}

void encabezadoHistoria(const Recorrido *r, const DFA *d){
    char fecha[32], nom[4];
    time_t ahora = time(NULL);
    strftime(fecha, sizeof fecha, "%d/%m/%Y %H:%M", localtime(&ahora));
    nombreEstado(d->inicial, nom);

    FILE *f = r->historia;
    fprintf(f, "Historia del automata \n");
    fprintf(f, "Archivo %s (%s) \n", r->texto->nombre, r->modoHTML ? "html, se ignoran las etiquetas" : "texto");
    fprintf(f, "Tamano: %ld bytes, %ld lineas \n", r->texto->largo, r->texto->lineas);
    fprintf(f, "Fecha: %s \n", fecha);
    fprintf(f, "DFA: %d estados, estado inicial %s \n\n", d->nestados, nom);
    fprintf(f, "Formato: linea  columna  caracter  estado anterior -> estado nuevo  [evento] \n");
}

int iniciarRecorrido(Recorrido *r, const Texto *t, const DFA *d, int npalabras){
    memset(r, 0, sizeof *r);

    r->texto = t;

    r->indice = 0;
    r->linea = 1;
    r->columna = 1;

    r->estado = d->inicial;
    r->estadoAnterior = d->inicial;

    r->modoHTML = (t->tipo == ARCH_HTML);
    r->dentroEtiqueta = 0;

    r->npalabras = npalabras;

    r->ocurrencias = malloc(CAPACIDAD_INICIAL * sizeof *r->ocurrencias);
    if(r->ocurrencias == NULL){
        printf("Sin memoria para la lista de ocurrencias \n");
        return 0;
    }
    r->capacidad = CAPACIDAD_INICIAL;

    nombreSalida("historia_", t->nombre, r->nombreHistoria, sizeof r->nombreHistoria);
    r->historia = fopen(r->nombreHistoria, "w");
    if(r->historia == NULL){
        printf("No se pudo crear %s \n", r->nombreHistoria);
        liberarRecorrido(r);
        return 0;
    }
    encabezadoHistoria(r, d);
    return 1;
}

int registrarOcurrencia(Recorrido *r, int palabra, long linea, long columna){
    if(r->nocurrencias == r->capacidad){
        long nuevaCapacidad = r->capacidad * 2;

        Ocurrencia *tmp = realloc(r->ocurrencias, nuevaCapacidad * sizeof *tmp);
        if(tmp == NULL){
            printf("Sin memoria para mas ocurrencias \n");
            return 0;
        }
        r->ocurrencias = tmp;
        r->capacidad = nuevaCapacidad;
    }

    Ocurrencia *o = &r->ocurrencias[r->nocurrencias++];
    o->palabra = palabra;
    o->linea = linea;
    o->columna = columna;

    r->contador[palabra]++;
    return 1;
}

void leerCaracter(const Texto *t, long indice, Caracter *c){
    const unsigned char *b = (const unsigned char *) t->datos + indice;
    long quedan = t->largo - indice;

    memset(c, 0, sizeof *c);

    if(b[0] < 0x80){
        c->bytes = 1;
        c->original[0] = (char) b[0];
        c->simbolo = (char) b[0];
        return;
    }

    int largo = 1;
    if((b[0] & 0xE0) == 0xC0)       largo = 2;
    else if((b[0] & 0xF0) == 0xE0)  largo = 3;
    else if((b[0] & 0xF8) == 0xF0)  largo = 4;

    int valido = (largo > 1 && largo <= quedan);
    for(int k = 1; valido && k < largo; k++)
        if((b[k] & 0xC0) != 0x80)
            valido = 0;

    if(!valido){
        c->bytes = 1;
        c->original[0] = (char) b[0];
        c->simbolo = '\0';
        return;
    }

    c->bytes = largo;
    memcpy(c->original, b, largo);
    c->simbolo = '\0';

    if(largo == 2 && b[0] == 0xC3){
        switch(b[1]){
            case 0xA1: case 0x81: c->simbolo = 'a'; break;   
            case 0xA9: case 0x89: c->simbolo = 'e'; break;
            case 0xAD: case 0x8D: c->simbolo = 'i'; break;
            case 0xB3: case 0x93: c->simbolo = 'o'; break;
            case 0xBA: case 0x9A: c->simbolo = 'u'; break;
            case 0xBC: case 0x9C: c->simbolo = 'u'; break; 
        }
        if(c->simbolo != '\0')
            c->normalizado = 1;
    }
}

int textoCaracter(const Caracter *c, char *buf, int tam);

void escribirHistoria(Recorrido *r, const DFA *d, const Palabras *p, const Caracter *c, int enEtiqueta, int palabra, long colInicial){
    char car[32], ant[4], nue[4];
    FILE *f = r->historia;
    if(f == NULL)
        return;

    int ancho = textoCaracter(c, car, sizeof car);
    nombreEstado(r->estadoAnterior, ant);
    nombreEstado(r->estado, nue);

    fprintf(f, "%6ld %5ld  %s", r->linea, r->columna, car);
    for(int k = ancho; k < 12; k++)
        fputc(' ', f);

    fprintf(f, " %3s -> %-3s  \"%s\"", ant, nue, d->prefijo[r->estado]);

    if(enEtiqueta)
        fprintf(f, "  [etiqueta]");
    if(palabra != -1)
        fprintf(f, "  ** FINAL: %s (inicio: linea %ld, col %ld)",
                p->texto[palabra], r->linea, colInicial);
    fprintf(f, "\n");
}

void cerrarHistoria(Recorrido *r){
    if(r->historia == NULL)
        return;

    fprintf(r->historia, "Fin %ld caracteres (%ld), %ld palabras encntradas \n", r->caracteres, r->texto->largo, r->nocurrencias);
}


int pasoDFA(Recorrido *r, const DFA *d, const Alfabeto *alf, const Palabras *p){
    const Texto *t = r->texto;

    if(r->indice >= t->largo){
        r->terminado = 1;
        return 0;
    }

    Caracter c;
    leerCaracter(t, r->indice, &c);

    int enEtiqueta = 0;
    if(r->modoHTML){
        if(r->dentroEtiqueta){
            enEtiqueta = 1;
            if(c.original[0] == '>' && c.bytes == 1)
                r->dentroEtiqueta = 0;
        }
        else if(c.original[0] == '<' &&c.bytes == 1){
            r->dentroEtiqueta = 1;
            enEtiqueta = 1;
        }
    }

    int col = enEtiqueta ? alf->otro : columnaDe(alf, c.simbolo);

    r->estadoAnterior = r->estado;
    r->estado = d->trans[r->estado][col];
    if(r->estado < 0)
        r->estado = d->inicial;

    int palabra = d->palabraDe[r->estado];
    long colInicio = 0;
    if(palabra != -1){
        colInicio = r->columna - p->largo[palabra] + 1;
        registrarOcurrencia(r, palabra, r->linea, colInicio); 
    }

    r->ultimo = c;
    r->ultimaLinea = r->linea;
    r->ultimaColumna = r->columna;
    r->ultimaEnEtiqueta = enEtiqueta;
    r->ultimaPalabra = palabra ;

    escribirHistoria(r, d, p, &c, enEtiqueta, palabra, colInicio);

    if(c.bytes == 1 && c.original[0] == '\n'){
        r->linea++;
        r->columna = 1;
    } else {
        r->columna++;
    }

    r->indice += c.bytes;
    r->caracteres++;
    if(r->indice >= t->largo)
        r->terminado = 1;
    return 1;
}

int textoCaracter(const Caracter *c, char *buf, int tam){
    if(c->bytes == 1){
        unsigned char b = (unsigned char) c->original[0];
        switch(b){
            case ' ': return snprintf(buf, tam, "[ESP]");
            case '\n': return snprintf(buf, tam, "[LF]");
            case '\r': return snprintf(buf, tam, "[CR]");
            case '\t': return snprintf(buf, tam, "[TAB]");
        }
        if(b < 32 || b == 127)
            return snprintf(buf, tam, "[%02X]", b);
        if(b >= 128)
            return snprintf(buf, tam, "[%02X]", b);
        return snprintf(buf, tam, "'%c'", b);
    }

    if(c->normalizado){
        snprintf(buf, tam, "'%s' (=%c)", c->original, c->simbolo);
        return 8;
    }
    snprintf(buf, tam, "'%s'", c->original);
    return 3;
}

void imprimirResumen(const Recorrido *r, const Palabras *p, FILE *f){
    char fecha[32];
    time_t ahora = time(NULL);
    strftime(fecha, sizeof fecha, "%d/%m/%Y %H:%M", localtime(&ahora));
    
    fprintf(f, "Resultados \n");
    fprintf(f, "Archivo:    %s (%s) \n", r->texto->nombre, r->modoHTML ? "html, sin etiquetas" : "texto");
    fprintf(f, "Fecha:  %s \n", fecha);

    fprintf(f, "Caracteres: %ld \n", r->caracteres);
    fprintf(f, "Lineas: %ld \n", r->texto->lineas);
    fprintf(f, "Palabras encontradas: %ld \n", r->nocurrencias);
    fprintf(f, "Conteo por palabra \n");

    for(int k = 0; k < p->n; k++)
        fprintf(f, "    %-10s %3ld \n", p->texto[k], r->contador[k]);

    fprintf(f, "\n Posiciones \n");
    if(r->nocurrencias == 0)
        fprintf(f, "No se encontro ninguna palabra reservada \n");

    for(long i = 0; i < r->nocurrencias; i++){
        const Ocurrencia *o = &r->ocurrencias[i];
        fprintf(f, "    %3ld) %-10s (%ld, %ld) \n", i + 1, p->texto[o->palabra], o->linea, o->columna);
    }

    fprintf(f, "\n Historia completa en: %s \n", r->nombreHistoria);
}

int guardarResultados(const Recorrido *r, const Palabras *p){
    char nombre[MAX_NOMBRE_SALIDA];
    nombreSalida("Resultados_", r->texto->nombre, nombre, sizeof nombre);

    FILE *f =fopen(nombre, "w");
    if(f== NULL){
        printf("No se pudo crear %s", nombre);
        return 0;
    }
    imprimirResumen(r, p, f);

    fclose(f);
    printf("Resultados guardados en: %s", nombre);
    return 1;
}

void calcularPadres(Vista *v, const DFA *d){
    for(int i = 0; i < d->nestados; i++){
        int len = (int) strlen(d->prefijo[i]);
        v->prof[i] = len;
        v->padre[i] = -1;
        v->letra[i] = (len > 0) ? d->prefijo[i][len - 1] : '\0';

        if(len == 0)
            continue;

        for(int j = 0; j < d->nestados; j++)
            if((int) strlen(d->prefijo[j]) == len - 1 && strncmp(d->prefijo[j], d->prefijo[i], len - 1) == 0){
                v->padre[i] = j;
                break;
            }
    }
}

float asignarRenglones(Vista *v, int e, int *siguiente){
    float primero = -1;

    for(char c = 'a'; c <= 'z'; c++)
        for(int h = 0; h < v->nestados; h++)
            if(v->padre[h] == e && v->letra[h] == c){
                float r = asignarRenglones(v, h, siguiente);
                if(primero < 0)
                    primero = r;
            }
    if(primero < 0){
        primero = (float) (*siguiente)++;
    }
    v->y[e] = primero;
    return primero;
}

void calcularPosiciones(Vista *v, const DFA *d){
    memset(v, 0, sizeof *v);
    v->nestados = d->nestados;

    calcularPadres(v, d);

    int siguiente = 0;
    asignarRenglones(v, d->inicial, &siguiente);
    v->nrenglones = siguiente;

    int profMax = 1;
    for(int i = 0; i < d->nestados; i++)
        if(v->prof[i] > profMax)
            profMax = v->prof[i];

    float dx = (float) (VENTANA_ANCHO - MARGEN_IZQ - MARGEN_DER) / profMax;
    float alto = (float) (ZONA_DFA_ALTO - MARGEN_ARRIBA - MARGEN_ABAJO);
    float dy = (v->nrenglones > 1) ? alto / (v->nrenglones - 1) : 0;

    for(int i = 0; i < d->nestados; i++){
        v->x[i] = MARGEN_IZQ + v->prof[i] * dx;
        v->y[i] = MARGEN_ARRIBA + v->y[i] * dy;
    }
    v->y[d->inicial] = MARGEN_ARRIBA + alto / 2;
}

void dibujarFlecha(Vector2 a, Vector2 b, float radio, const char *etiqueta, float grosor, Color color){
    float dx = b.x - a.x, dy = b.y - a.y;
    float largo = sqrtf(dx * dx + dy * dy);
    if(largo < 1)
        return;
    float ux = dx / largo, uy = dy / largo;     

    Vector2 ini = { a.x + ux * radio, a.y + uy * radio };
    Vector2 fin = { b.x - ux * radio, b.y - uy * radio };
    DrawLineEx(ini, fin, grosor, color);

    float tam = 8;
    Vector2 base = { fin.x - ux * tam, fin.y - uy * tam };
    Vector2 p1 = { base.x - uy * tam * 0.5f, base.y + ux * tam * 0.5f };
    Vector2 p2 = { base.x + uy * tam * 0.5f, base.y - ux * tam * 0.5f };
    DrawTriangle(fin, p2, p1, color);
    DrawTriangle(fin, p1, p2, color);   

    if(etiqueta != NULL && etiqueta[0] != '\0'){
        int w = MeasureText(etiqueta, 14);
        float mx = (ini.x + fin.x) / 2, my = (ini.y + fin.y) / 2;
        DrawText(etiqueta, (int) (mx - w / 2.0f), (int) (my - 16), 14, color);
    }
}

void dibujarEstado(const Vista *v, const DFA *d, int e, Color relleno, Color borde){
    char nom[4];
    nombreEstado(e, nom);

    DrawCircle((int) v->x[e], (int) v->y[e], RADIO_ESTADO, relleno);
    DrawCircleLines((int) v->x[e], (int) v->y[e], RADIO_ESTADO, borde);
    if(d->palabraDe[e] != -1)
        DrawCircleLines((int) v->x[e], (int) v->y[e], RADIO_ESTADO - 4, borde);

    int w = MeasureText(nom, 12);
    DrawText(nom, (int) (v->x[e] - w / 2.0f), (int) (v->y[e] - 6), 12, borde);
}

void dibujarDFA(const Vista *v, const DFA *d, const Palabras *p){
    char etq[2] = { 0, 0 };

    for(int i = 0; i < v->nestados; i++){
        if(v->padre[i] < 0)
            continue;
        int pa = v->padre[i];
        etq[0] = v->letra[i];
        dibujarFlecha((Vector2){ v->x[pa], v->y[pa] }, (Vector2){ v->x[i], v->y[i] }, RADIO_ESTADO, etq, 1.5f, GRAY);
    }

    int a = d->inicial;
    dibujarFlecha((Vector2){ v->x[a] - 60, v->y[a] }, (Vector2){ v->x[a], v->y[a] }, RADIO_ESTADO, NULL, 1.5f, DARKGRAY);
    DrawText("inicio", (int) v->x[a] - 70, (int) v->y[a] - 22, 12, DARKGRAY);

    for(int i = 0; i < v->nestados; i++)
        dibujarEstado(v, d, i, WHITE, (d->palabraDe[i] != -1) ? DARKGREEN : DARKGRAY);

    for(int i = 0; i < v->nestados; i++)
        if(d->palabraDe[i] != -1)
            DrawText(p->texto[d->palabraDe[i]], (int) (v->x[i] + RADIO_ESTADO + 8), (int) (v->y[i] - 7), 14, DARKGREEN);

    DrawText("Solo se dibujan las transiciones que avanzan en una palabra. " "Las demas llevan a A o al prefijo que corresponda.", 20, ZONA_DFA_ALTO - 18, 12, GRAY);
}

int estadoBajoMouse(const Vista *v, Vector2 m){
    for(int i = 0; i < v->nestados; i++){
        float dx = m.x - v->x[i], dy = m.y - v->y[i];
        if(dx * dx + dy * dy <= RADIO_ESTADO * RADIO_ESTADO)
            return i;
    }
    return -1;
}

void dibujarInfoEstado(const Vista *v, const DFA *d, const Palabras *p, int e){
    char nom[4], conj[256], l1[300], l2[300], l3[64] = "";
    nombreEstado(e, nom);
    textoConjunto(d->subconj[e], d->tamanio[e], conj, sizeof conj);

    snprintf(l1, sizeof l1, "%s  prefijo \"%s\"", nom, d->prefijo[e]);
    snprintf(l2, sizeof l2, "subconjunto %s", conj);
    if(d->palabraDe[e] != -1)
        snprintf(l3, sizeof l3, "final: %s", p->texto[d->palabraDe[e]]);

    int w = MeasureText(l2, 14);
    if(MeasureText(l1, 14) > w) w = MeasureText(l1, 14);
    int h = l3[0] ? 62 : 44;

    int bx = (int) v->x[e] + RADIO_ESTADO + 6;
    int by = (int) v->y[e] + RADIO_ESTADO + 6;
    if(bx + w + 16 > VENTANA_ANCHO) bx = VENTANA_ANCHO - w - 16;
    if(by + h > ZONA_DFA_ALTO) by = (int) v->y[e] - RADIO_ESTADO - 6 - h;

    DrawRectangle(bx, by, w + 12, h, (Color){ 255, 255, 230, 240 });
    DrawRectangleLines(bx, by, w + 12, h, DARKGRAY);
    DrawText(l1, bx + 6, by + 6, 14, BLACK);
    DrawText(l2, bx + 6, by + 24, 14, DARKGRAY);
    if(l3[0])
        DrawText(l3, bx + 6, by + 42, 14, DARKGREEN);
}

char caracterVisible(const Caracter *c){
    if(c->bytes == 1){
        unsigned char b = (unsigned char) c->original[0];
        if(b == '\t') return ' ';
        if(b < 32 || b >= 127) return ' ';
        return (char) b;
    }

    const unsigned char *o = (const unsigned char *) c->original;

    if(c->normalizado)
        return (o[1] < 0xA0) ? (char) toupper((unsigned char) c->simbolo) : c->simbolo;

    if(c->bytes == 2 && o[0] == 0xC3 && o[1] == 0xB1) return 'n';   
    if(c->bytes == 2 && o[0] == 0xC3 && o[1] == 0x91) return 'N';
    if(c->bytes == 2 && o[0] == 0xC2 && o[1] == 0xBF) return '?';   
    if(c->bytes == 2 && o[0] == 0xC2 && o[1] == 0xA1) return '!';   
    if(c->bytes == 3 && o[0] == 0xE2 && o[1] == 0x80){
        if(o[2] == 0x9C || o[2] == 0x9D) return '"';                 
        if(o[2] == 0x98 || o[2] == 0x99) return '\'';                
        if(o[2] == 0x93 || o[2] == 0x94) return '-';                 
    }
    return '?';
}

void fragmentoActual(const Recorrido *r, char *antes, char *actual, char *despues){
    const Texto *t = r->texto;
    long pos = r->indice - r->ultimo.bytes;     
    Caracter c;

    antes[0] = despues[0] = '\0';
    actual[0] = ' ';
    actual[1] = '\0';

    if(r->caracteres == 0)
        return;

    long ini = pos;
    while(ini > 0 && t->datos[ini - 1] != '\n')
        ini--;

    char buf[1024];
    int n = 0;
    for(long i = ini; i < pos && n < (int) sizeof buf - 1; ){
        leerCaracter(t, i, &c);
        if(!(c.bytes == 1 && c.original[0] == '\r'))
            buf[n++] = caracterVisible(&c);
        i += c.bytes;
    }
    buf[n] = '\0';
    int desde = (n > CARACTERES_CONTEXTO) ? n - CARACTERES_CONTEXTO : 0;
    strcpy(antes, buf + desde);

    actual[0] = (r->ultimo.bytes == 1 && r->ultimo.original[0] == '\n') ? ' ' : caracterVisible(&r->ultimo);

    n = 0;
    for(long i = r->indice; i < t->largo && n < CARACTERES_CONTEXTO; ){
        leerCaracter(t, i, &c);
        if(c.bytes == 1 && (c.original[0] == '\n' || c.original[0] == '\r'))
            break;
        despues[n++] = caracterVisible(&c);
        i += c.bytes;
    }
    despues[n] = '\0';
}

void dibujarTransicionActual(const Vista *v, const DFA *d, const Palabras *p, const Recorrido *r, const Animacion *an){
    int e = r->estado, ant = r->estadoAnterior;
    char etq[2] = { caracterVisible(&r->ultimo), '\0' };
    Vector2 pa = { v->x[ant], v->y[ant] }, pe = { v->x[e], v->y[e] };

    if(r->caracteres > 0 && ant != e){
        if(v->padre[e] == ant){
            dibujarFlecha(pa, pe, RADIO_ESTADO, etq, 3.5f, COLOR_TRANSICION);
        }
        else if(e != d->inicial){
            float mx = (pa.x + pe.x) / 2, my = (pa.y + pe.y) / 2;
            float dx = pe.x - pa.x, dy = pe.y - pa.y;
            float largo = sqrtf(dx * dx + dy * dy);
            if(largo < 1) largo = 1;
            Vector2 ctrl = { mx - dy / largo * 60, my + dx / largo * 60 };

            float tx = pe.x - ctrl.x, ty = pe.y - ctrl.y;
            float tl = sqrtf(tx * tx + ty * ty);
            if(tl < 1) tl = 1;
            Vector2 fin = { pe.x - tx / tl * RADIO_ESTADO, pe.y - ty / tl * RADIO_ESTADO };

            DrawSplineSegmentBezierQuadratic(pa, ctrl, fin, 3.0f, COLOR_REGRESO);
            dibujarFlecha((Vector2){ fin.x - tx / tl * 12, fin.y - ty / tl * 12 }, fin, 0, NULL, 3.0f, COLOR_REGRESO);
            DrawText(etq, (int) ctrl.x, (int) ctrl.y - 8, 16, COLOR_REGRESO);
        }
    }

    if(ant != e)
        dibujarEstado(v, d, ant, COLOR_ANTERIOR, DARKGRAY);
    dibujarEstado(v, d, e, COLOR_ACTUAL, BLACK);

    if(an->parpadeo > 0 && an->estadoFinal >= 0){
        int f = an->estadoFinal;
        int encendido = ((int) (an->parpadeo * 8)) % 2 == 0;
        if(encendido){
            DrawCircle((int) v->x[f], (int) v->y[f], RADIO_ESTADO + 6, Fade(COLOR_FINAL, 0.35f));
            dibujarEstado(v, d, f, COLOR_FINAL, WHITE);
        }
        const char *pal = p->texto[an->palabraFinal];
        int w = MeasureText(pal, 18);
        DrawText(pal, (int) (v->x[f] - w / 2.0f), (int) (v->y[f] - RADIO_ESTADO - 22), 18, COLOR_FINAL);
    }
}

void dibujarPanel(const Recorrido *r, const DFA *d, const Palabras *p, const Animacion *an){
    const Texto *t = r->texto;
    int y0 = ZONA_DFA_ALTO + 8;
    char buf[512];

    DrawRectangle(0, ZONA_DFA_ALTO, VENTANA_ANCHO, VENTANA_ALTO - ZONA_DFA_ALTO, (Color){ 235, 235, 235, 255 });
    DrawLine(0, ZONA_DFA_ALTO, VENTANA_ANCHO, ZONA_DFA_ALTO, GRAY);

    snprintf(buf, sizeof buf, "Archivo: %s (%s)", t->nombre, r->modoHTML ? "html" : "texto");
    DrawText(buf, 20, y0, 16, DARKGRAY);

    snprintf(buf, sizeof buf, "Velocidad: %d car/s   %s   Pausa al encontrar: %s", VELOCIDADES[an->nivel], an->pausa ? "[PAUSA]" : "", an->pausaAuto ? "SI" : "no");
    DrawText(buf, VENTANA_ANCHO - MeasureText(buf, 16) - 20, y0, 16, an->pausa ? MAROON : DARKGRAY);

    char antes[CARACTERES_CONTEXTO + 2], actual[2], despues[CARACTERES_CONTEXTO + 2];
    fragmentoActual(r, antes, actual, despues);

    int x = 20, yt = y0 + 30;
    DrawText("Texto:", x, yt, 18, DARKGRAY);
    x += MeasureText("Texto:", 18) + 12;
    DrawText(antes, x, yt, 18, BLACK);
    x += MeasureText(antes, 18) + (antes[0] ? 3 : 0);
    int wa = MeasureText(actual, 18);
    if(wa < 8) wa = 8;
    DrawRectangle(x - 2, yt - 3, wa + 4, 24, COLOR_ACTUAL);
    DrawText(actual, x, yt, 18, BLACK);
    x += wa + 3;
    DrawText(despues, x, yt, 18, DARKGRAY);

    if(r->ultimaEnEtiqueta)
        DrawText("[etiqueta]", VENTANA_ANCHO - 120, yt, 18, MAROON);

    char ant[4], nue[4], car[32];
    nombreEstado(r->estadoAnterior, ant);
    nombreEstado(r->estado, nue);
    if(r->caracteres == 0)
        snprintf(car, sizeof car, "-");
    else if(r->ultimo.bytes == 1 && r->ultimo.original[0] == ' ')
        snprintf(car, sizeof car, "[ESP]");
    else if(r->ultimo.bytes == 1 && r->ultimo.original[0] == '\n')
        snprintf(car, sizeof car, "[LF]");
    else if(r->ultimo.bytes == 1 && r->ultimo.original[0] == '\r')
        snprintf(car, sizeof car, "[CR]");
    else
        snprintf(car, sizeof car, "'%c'", caracterVisible(&r->ultimo));

    snprintf(buf, sizeof buf, "Linea %ld, columna %ld    caracter %s    %s -> %s    prefijo \"%s\"", r->ultimaLinea, r->ultimaColumna, car, ant, nue, d->prefijo[r->estado]);
    DrawText(buf, 20, y0 + 62, 18, BLACK);

    float avance = (t->largo > 0) ? (float) r->indice / t->largo : 1;
    int bx = 20, by = y0 + 92, bw = 600, bh = 16;
    DrawRectangle(bx, by, bw, bh, LIGHTGRAY);
    DrawRectangle(bx, by, (int) (bw * avance), bh, (Color){ 90, 140, 220, 255 });
    DrawRectangleLines(bx, by, bw, bh, GRAY);
    snprintf(buf, sizeof buf, "%ld caracteres procesados (%.0f%%)", r->caracteres, avance * 100);
    DrawText(buf, bx + bw + 12, by, 16, DARKGRAY);

    x = 20;
    int yc = y0 + 122;
    for(int k = 0; k < p->n; k++){
        snprintf(buf, sizeof buf, "%s: %ld", p->texto[k], r->contador[k]);
        int w = MeasureText(buf, 18);
        if(an->parpadeo > 0 && an->palabraFinal == k)
            DrawRectangle(x - 4, yc - 3, w + 8, 24, Fade(COLOR_FINAL, 0.35f));
        DrawText(buf, x, yc, 18, (r->contador[k] > 0) ? DARKGREEN : GRAY);
        x += w + 24;
    }

    int pos = snprintf(buf, sizeof buf, "Ultimas: ");
    long desde = (r->nocurrencias > 5) ? r->nocurrencias - 5 : 0;
    for(long i = r->nocurrencias - 1; i >= desde && pos < (int) sizeof buf; i--){
        const Ocurrencia *o = &r->ocurrencias[i];
        pos += snprintf(buf + pos, sizeof buf - pos, "%s (%ld,%ld)   ",
                        p->texto[o->palabra], o->linea, o->columna);
    }
    if(r->nocurrencias == 0)
        snprintf(buf, sizeof buf, "Ultimas: (ninguna todavia)");
    DrawText(buf, 20, y0 + 152, 16, DARKGRAY);

    if(r->terminado){
        snprintf(buf, sizeof buf, "TERMINADO: %ld palabras encontradas. Esc para cerrar y ver los resultados.", r->nocurrencias);
        DrawText(buf, 20, y0 + 190, 20, COLOR_FINAL);
    } else {
        DrawText("Espacio: pausa   Arriba/Abajo: velocidad   Derecha: un paso (en pausa)   " "Enter: saltar al final   P: pausa al encontrar   Esc: terminar", 20, y0 + 192, 16, GRAY);
    }
}

int avanzarAnimado(Recorrido *r, const DFA *d, const Alfabeto *alf, const Palabras *p, Animacion *an){
    if(!pasoDFA(r, d, alf, p))
        return 0;

    if(r->ultimaPalabra != -1){
        an->parpadeo = TIEMPO_PARPADEO;
        an->estadoFinal = r->estado;
        an->palabraFinal = r->ultimaPalabra;
        if(an->pausaAuto)
            an->pausa = 1;
    }
    return 1;
}

void terminarSinAnimar(Recorrido *r, const DFA *d, const Alfabeto *alf, const Palabras *p){
    while(pasoDFA(r, d, alf, p));
}

void manejarControles(Animacion *an, Recorrido *r, const DFA *d, const Alfabeto *alf, const Palabras *p){
    if(IsKeyPressed(KEY_SPACE))
        an->pausa = !an->pausa;

    if(IsKeyPressed(KEY_UP) && an->nivel < N_VELOCIDADES - 1)
        an->nivel++;

    if(IsKeyPressed(KEY_DOWN) && an->nivel > 0)
        an->nivel--;

    if(IsKeyPressed(KEY_P))
        an->pausaAuto = !an->pausaAuto;

    if(an->pausa && (IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT)))
        avanzarAnimado(r, d, alf, p, an);

    if(IsKeyPressed(KEY_ENTER))
        terminarSinAnimar(r, d, alf, p);
}

void cicloGrafico(const Vista *v, const DFA *d, const Alfabeto *alf, const Palabras *p,Recorrido *r){
    Animacion an = {0};
    an.nivel = 3;              
    an.estadoFinal = -1;
    an.palabraFinal = -1;

    char titulo[MAX_NOMBRE_ARCHIVO + 32];
    snprintf(titulo, sizeof titulo, "DFA - %s", r->texto->nombre);

    SetTraceLogLevel(LOG_WARNING);
    InitWindow(VENTANA_ANCHO, VENTANA_ALTO, titulo);
    SetTargetFPS(60);

    while(!WindowShouldClose()){
        float dt = GetFrameTime();

        manejarControles(&an, r, d, alf, p);

        if(!an.pausa && !r->terminado){
            an.acumulador += VELOCIDADES[an.nivel] * dt;
            int pasos = (int) an.acumulador;
            an.acumulador -= pasos;
            for(int k = 0; k < pasos && !r->terminado && !an.pausa; k++)
                avanzarAnimado(r, d, alf, p, &an);
            if(an.pausa)
                an.acumulador = 0;
        }

        if(an.parpadeo > 0)
            an.parpadeo -= dt;

        BeginDrawing();
        ClearBackground(RAYWHITE);
        dibujarDFA(v, d, p);
        dibujarTransicionActual(v, d, p, r, &an);

        int e = estadoBajoMouse(v, GetMousePosition());
        if(e != -1)
            dibujarInfoEstado(v, d, p, e);

        dibujarPanel(r, d, p, &an);
        EndDrawing();
    }

    if(!r->terminado)
        terminarSinAnimar(r, d, alf, p);

    CloseWindow();
}

int main(void){
    Palabras pal;
    Alfabeto alf;
    NFA nfa;
    DFA dfa;

    char nombre[MAX_NOMBRE_ARCHIVO];
    TipoArchivo tipo;
    Texto texto;
    Recorrido rec;

    if(cargarPalabras(&pal, ARCHIVO_PALABRAS) == 0){
        printf("No hay palabras para buscar \n");
        return 1;
    }

    construirAlfabeto(&alf, &pal);
    

    if(!construccionNFA(&nfa, &pal, &alf))
        return 1; 

    if(!construirDFA(&dfa, &nfa)){
        liberarNFA(&nfa);
        return 1;
    }
    marcarFinales(&dfa, &nfa);
    
    if(!etiquetarEstados(&dfa, &nfa, &pal) || !guardarConversion(ARCHIVO_CONVERSION, &pal, &alf, &nfa, &dfa)){
        liberarDFA(&dfa);
        liberarNFA(&nfa);
        return 1;
    }

    printf("NFA: %d estados -> DFA: %d estados, %d finales \n", nfa.nestados, dfa.nestados, dfa.nfinales);
    printf("Conversion guardada en %s \n", ARCHIVO_CONVERSION);
    liberarNFA(&nfa);

    static Vista vista;
    calcularPosiciones(&vista, &dfa);

    while((tipo = menuArchivos(nombre, sizeof nombre)) != ARCH_SALIR){
        if(!cargarTexto(&texto, nombre, tipo))
            continue;

    printf("Archivo cargado: %s (%s) \n", texto.nombre, texto.tipo ==ARCH_TXT ? "texto" : "html");
    printf(" %ld bytes, %ld lineas \n", texto.largo, texto.lineas);

    if(!iniciarRecorrido(&rec, &texto, &dfa, pal.n)){
        liberarTexto(&texto);
        continue;
        }
        printf("    Historia: %s \n", rec.nombreHistoria);

        printf("Abriendo la ventana (tecla esc para terminar9 \n");
        cicloGrafico(&vista, &dfa, &alf, &pal, &rec);

        cerrarHistoria(&rec);
        imprimirResumen(&rec, &pal, stdout);
        guardarResultados(&rec, &pal);

        liberarRecorrido(&rec);
        liberarTexto(&texto);
    }

    liberarDFA(&dfa);

    return 0;
}
