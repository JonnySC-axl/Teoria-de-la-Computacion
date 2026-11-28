#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define MAX_PALABRAS 16
#define MAX_LARGO_PALABRA 32
#define ARCHIVO_PALABRAS "palabras.txt"

static const char *PALABRAS_POR_DEFECTO[] = {
    "explosivo", "muerte", "masacre", "armas", "asesinar", "odio", "venganza", "ataque"
};

#define N_POR_DEFECTO (int)(sizeof PALABRAS_POR_DEFECTO / sizeof PALABRAS_POR_DEFECTO[0])

typedef struct{
    char texto[MAX_PALABRAS][MAX_LARGO_PALABRA];
    int largo[MAX_PALABRAS];
    int n;
} Palabras;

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

int main(void){
    Palabras pal;

    if(cargarPalabras(&pal, ARCHIVO_PALABRAS) == 0){
        printf("No hay palabras para buscar \n");
        return 1;
    }
    imprimirPalabras(&pal);
    return 0;
}