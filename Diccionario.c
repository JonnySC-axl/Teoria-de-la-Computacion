#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>

#define MAX_PALABRAS 16
#define MAX_LARGO_PALABRA 32
#define ARCHIVO_PALABRAS "palabras.txt"
#define MAX_LETRAS 26

#define MAX_COLUMNAS (MAX_LETRAS + 1)
#define MAX_DESTINOS (MAX_PALABRAS + 1)
#define ARCHIVO_NFA "nfa.txt"

static const char *PALABRAS_POR_DEFECTO[] = {
    "explosivo", "muerte", "masacre", "armas", "asesinar", "odio", "venganza", "ataque"
};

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

int main(void){
    Palabras pal;
    Alfabeto alf;
    NFA nfa;

    if(cargarPalabras(&pal, ARCHIVO_PALABRAS) == 0){
        printf("No hay palabras para buscar \n");
        return 1;
    }
    imprimirPalabras(&pal);
    ("\n");

    construirAlfabeto(&alf, &pal);
    imprimirAlfabeto(&alf, stdout);

    if(!construccionNFA(&nfa, &pal, &alf))
        return 1; 

    FILE *f = fopen(ARCHIVO_NFA, "w");
    if(f == NULL){
        printf("No8 se pudo crear %s \n", ARCHIVO_NFA);
        liberarNFA(&nfa);
        return 1;
    }
    imprimirNFA(&nfa, &alf, &pal, f);
    fclose(f);

    printf("NFA Construido \n");
    printf("Tabla fguardada en %s\n\n", ARCHIVO_NFA);

    printf("Transiciones de q0: \n");
    for(int c = 0; c < nfa.ncolumnas; c++){
        char buf[256];
        textoConjunto(nfa.tabla[0].destinos[c], nfa.tabla[0].conteo[c], buf, sizeof buf);
        if( c == alf.otro)
            printf("otro -> %s \n", buf);
        else
            printf(" '%c' -> %s \n", alf.letras[c], buf);
    }

    liberarNFA(&nfa);
    return 0;
}
