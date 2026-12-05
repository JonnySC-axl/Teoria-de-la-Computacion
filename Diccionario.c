#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <time.h>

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
}Recorrido;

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

void probarOcurrencia(Recorrido*r, const Palabras *p){
    const int N = 200;
    long capacidadAntes = r->capacidad;

    printf("\nPrueba del paso 10: registrando %d ocurrencias falsas \n", N);
    printf("  capacidad inicial: %ld \n", r->capacidad);

    for(int i = 0; i < N; i++){
        /* Datos falsos pero predecibles para poder revisarlos despues */
        int palabra = i % p->n;
        long linea = i / 10 + 1;
        long columna = (i % 10) * 5 + 1;

        if(!registrarOcurrencia(r, palabra, linea, columna)){
            printf("  fallo en la ocurrencia %d \n", i);
            return;
        }
        if(r->capacidad != capacidadAntes){
            printf("  crecio de %ld a %ld al registrar la ocurrencia %d \n",
                capacidadAntes, r->capacidad, i);
            capacidadAntes = r->capacidad;
        }
    }

    /* La suma de los contadores debe ser igual al total */
    long suma = 0;
    for(int k = 0; k < p->n; k++)
        suma += r->contador[k];

    printf("  ocurrencias: %ld, suma de contadores: %ld, capacidad final: %ld \n",
        r->nocurrencias, suma, r->capacidad);

    /* Revisa algunas: la 64 es la primera despues del primer crecimiento */
    int revisar[] = { 0, 63, 64, 128, 199 };
    int errores = 0;
    for(int k = 0; k < 5; k++){
        int i = revisar[k];
        Ocurrencia *o = &r->ocurrencias[i];
        int ok = o->palabra == i % p->n &&
                o->linea == i / 10 + 1 &&
                o->columna == (i % 10) * 5 + 1;
        printf("  #%-3d %-10s linea %3ld, col %3ld  %s \n", i, p->texto[o->palabra],
            o->linea, o->columna, ok ? "ok" : "ERROR");
        if(!ok)
            errores++;
    }
    printf("  %s \n", (errores == 0 && suma == N) ? "Prueba correcta" : "Prueba con errores");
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

        probarOcurrencia(&rec, &pal);

        liberarRecorrido(&rec);
        liberarTexto(&texto);
    }

    liberarNFA(&nfa);

    return 0;
}
