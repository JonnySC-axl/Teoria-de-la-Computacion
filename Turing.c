#include <stdio.h>
#include <stdlib.h> 
#include <string.h> 

#define MAX_LEN 100000
#define MAZ_ANIM 20
#define MAX_ESTADOS 16
#define MAX_SIMBOLOS 16
#define NO_SIMBOLOS ((size_t) - 1)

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

void escribirDI(FILE *f, const Maquina *m){
    size_t fin = m->tam;
    while(fin > m->cabeza + 1 && m->cinta[fin - 1] == blanco)
        fin--;

    fwrite(m->cinta, 1, m->cabeza, f);
    if(m->cabeza > 0)
        fputc(' ', f);
    fprintf(f, "q%zu ", m->estado);
    fwrite(m->cinta + m->cabeza, 1, fin - m->cabeza, f);
    fputc('\n', f);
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

int main(int argc, char *argv[]){
    if(argc > 2){
        fprintf(stderr, "Uso: %s [tabla.txt]", argv[0]);
        return 1;
    }

    if(argc == 2)
        cargarTabla(argv[1]);
    else
        inicializarTabla();

    imprimirTabla();

    Maquina m;
    printf("\nTraza de \"0011\":\n");
    if(!iniciarMaquina(&m, "0011", 4))
        return 1;
    Resultado r = ejecutar(&m, stdout);          
    printf("%s en %llu pasos (esperado: %llu)\n", r == ACEPTA ? "ACEPTADA" : "RECHAZADA", m.pasos, pasosTeoricos(2));
    liberarMaquina(&m);

    const char *pruebas[] = { "01", "000111", "0000011111", "", "0", "1", "10", "001", "011", "0101", "0110" };
    size_t npruebas = sizeof pruebas / sizeof pruebas[0];   
    printf("\n %-12s %-10s %s\n", "Cadena", "Resultado", "Pasos");
    for(size_t i = 0; i < npruebas; i++){
        size_t largo = strlen(pruebas[i]);
        if(!iniciarMaquina(&m, pruebas[i], largo))
            return 1;
        r = ejecutar(&m, NULL);                  
        printf(" %-12s %-10s %llu", largo ? pruebas[i] : "(vacia)", r == ACEPTA ? "ACEPTADA" : "RECHAZADA", m.pasos);
        if(r == ACEPTA)                          
            printf("  (esperado: %llu)", pasosTeoricos(largo / 2));
        printf("\n");
        liberarMaquina(&m);
    }

    return 0;
}
