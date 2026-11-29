#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define MAX_PALABRAS 16
#define MAX_LARGO_PALABRA 32
#define ARCHIVO_PALABRAS "palabras.txt"
#define MAX_LETRAS 26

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

int main(void){
    Palabras pal;
    Alfabeto alf;

    if(cargarPalabras(&pal, ARCHIVO_PALABRAS) == 0){
        printf("No hay palabras para buscar \n");
        return 1;
    }
    imprimirPalabras(&pal);
    ("\n");

    construirAlfabeto(&alf, &pal);
    imprimirAlfabeto(&alf, stdout);

    const char *prueba = "Muerte, bi";
    printf("Prueba con \"%s\": \n", prueba);
    for(int i = 0; prueba[i]; i++){
        int col = columnaDe(&alf, prueba[i]);

        printf("'%c' -> col %2d%s \n", prueba[i], col, col == alf.otro ? " (otro)" : "");
    }
    return 0;
}
