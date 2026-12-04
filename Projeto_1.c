/*
 * Projeto x1 - Adivinhe o Numero do Vilao
 *
 * Voce foi capturado pelo vilao Cipher. Para escapar, hackeie o terminal
 * dele adivinhando o codigo de acesso. Dois modos:
 *   1) o humano adivinha o numero sorteado pelo computador;
 *   2) o computador adivinha o numero do humano com busca binaria.
 *
 * Compilar: gcc -std=c99 -Wall -Wextra -pedantic Projeto_1.c -o projeto1 -lm
 *
 * Organizacao do arquivo:
 *   1. Constantes e estruturas de dados
 *   2. Leitura validada do teclado
 *   3. Ranking (vetor ordenado + arquivo ranking.txt)
 *   4. Dificuldade e termometro quente/frio
 *   5. Modo humano e modo IA
 *   6. Menu e main
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <math.h>

/* ===================================================================
 * 1. CONSTANTES E ESTRUTURAS DE DADOS
 * =================================================================== */

#define MAX_RANKING     10
#define TAM_NOME        50
#define ARQUIVO_RANKING "ranking.txt"

#define NIVEL_FACIL   1
#define NIVEL_MEDIO   2
#define NIVEL_DIFICIL 3

/* Valor devolvido pelas funções de leitura quando a entrada acabou (EOF,
 * ex.: Ctrl+Z no Windows / Ctrl+D no Linux). Todos os intervalos do jogo
 * são >= 0, então -1 nunca é uma resposta válida e pode servir de sinal. */
#define ENTRADA_FIM (-1)

/* Códigos de cor ANSI usados no termômetro quente/frio. */
#define COR_RESET    "\033[0m"
#define COR_VERDE    "\033[1;32m"
#define COR_VERMELHO "\033[1;31m"
#define COR_LARANJA  "\033[0;31m"
#define COR_AMARELO  "\033[1;33m"
#define COR_CIANO    "\033[0;36m"
#define COR_AZUL     "\033[1;34m"

/* Um resultado do ranking.
 * - nome e tentativas: campos pedidos no enunciado.
 * - nivel: extensão para o bônus de dificuldade. Mostra em que nível a
 *   vitória aconteceu e desempata: com o mesmo número de tentativas, quem
 *   venceu num nível mais difícil fica na frente. */
typedef struct {
    char nome[TAM_NOME];
    int tentativas;
    int nivel;
} Jogador;

/* O ranking é um vetor de tamanho fixo (10 posições) mais um contador de
 * posições ocupadas. O vetor fixo basta porque o tamanho máximo é conhecido
 * e pequeno: não precisa de malloc nem de lista ligada, e o acesso por
 * índice deixa a inserção ordenada simples. Ele é declarado dentro de
 * main() e passado por ponteiro: não existe vetor global. */
typedef struct {
    Jogador jogadores[MAX_RANKING];
    int quantidade;
} Ranking;

/* Agrupa o que depende do nível escolhido, para não passar três
 * parâmetros soltos entre as funções. */
typedef struct {
    int nivel;          /* NIVEL_FACIL, NIVEL_MEDIO ou NIVEL_DIFICIL */
    int limite;         /* o número secreto fica em [1, limite] */
    int maxTentativas;  /* ceil(log2(limite)): pior caso da busca binária */
} Dificuldade;

/* ===================================================================
 * 2. LEITURA VALIDADA DO TECLADO
 * =================================================================== */

/* Descarta o resto da linha digitada. É o while(getchar() != '\n') do
 * enunciado, mas também para em EOF; sem isso o laço nunca terminaria se
 * a entrada acabasse. */
void limparBuffer(void)
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {
    }
}

/* Consome o resto da linha e diz se só havia espaços nela.
 * Assim "12abc" é rejeitado e "12   " é aceito. */
int restoDaLinhaVazio(void)
{
    int c;
    int vazio = 1;
    while ((c = getchar()) != '\n' && c != EOF) {
        if (!isspace(c)) {
            vazio = 0;
        }
    }
    return vazio;
}

/* Lê um inteiro em [min, max]. Repete a pergunta enquanto a entrada for
 * inválida, sem travar. Retorna ENTRADA_FIM se a entrada terminar. */
int lerInteiro(const char *mensagem, int min, int max)
{
    int valor;
    int lidos;

    for (;;) {
        printf("%s", mensagem);
        lidos = scanf("%d", &valor);

        if (lidos == EOF) {
            return ENTRADA_FIM;
        }
        if (lidos != 1) {
            limparBuffer(); /* tira da entrada o texto que o scanf recusou */
            printf("  Entrada invalida: digite um numero.\n");
            continue;
        }
        if (!restoDaLinhaVazio()) {
            printf("  Entrada invalida: digite apenas o numero.\n");
            continue;
        }
        if (valor < min || valor > max) {
            printf("  Fora do intervalo: digite entre %d e %d.\n", min, max);
            continue;
        }
        return valor;
    }
}

/* Lê um único símbolo entre os aceitos (ex.: "<>="), ignorando espaços.
 * Retorna o símbolo ou ENTRADA_FIM. */
int lerSimbolo(const char *mensagem, const char *aceitos)
{
    int c;

    for (;;) {
        printf("%s", mensagem);
        do {
            c = getchar();
        } while (c == ' ' || c == '\t');

        if (c == EOF) {
            return ENTRADA_FIM;
        }
        if (c == '\n') {
            continue; /* linha em branco: pergunta de novo */
        }
        if (strchr(aceitos, c) != NULL && restoDaLinhaVazio()) {
            return c;
        }
        if (strchr(aceitos, c) == NULL) {
            limparBuffer();
        }
        printf("  Resposta invalida: use um destes simbolos: %s\n", aceitos);
    }
}

/* Lê uma linha de texto sem o '\n'. Usa "Anonimo" se vier vazia. */
void lerTexto(const char *mensagem, char *destino, int tamanho)
{
    size_t len;

    printf("%s", mensagem);
    if (fgets(destino, tamanho, stdin) == NULL) {
        destino[0] = '\0';
    }

    len = strlen(destino);
    if (len > 0 && destino[len - 1] == '\n') {
        destino[len - 1] = '\0';
    } else if (len == (size_t)(tamanho - 1)) {
        limparBuffer(); /* nome maior que o vetor: descarta o excesso */
    }

    if (destino[0] == '\0') {
        strncpy(destino, "Anonimo", (size_t)tamanho - 1);
        destino[tamanho - 1] = '\0';
    }
}

/* ===================================================================
 * 3. RANKING
 * =================================================================== */

const char *nomeDoNivel(int nivel)
{
    switch (nivel) {
    case NIVEL_FACIL:   return "Facil";
    case NIVEL_MEDIO:   return "Medio";
    case NIVEL_DIFICIL: return "Dificil";
    default:            return "?";
    }
}

void inicializarRanking(Ranking *r)
{
    r->quantidade = 0;
}

/* Retorna 1 se 'a' é um resultado melhor que 'b'. */
int melhorQue(const Jogador *a, const Jogador *b)
{
    if (a->tentativas != b->tentativas) {
        return a->tentativas < b->tentativas;
    }
    return a->nivel > b->nivel;
}

/* Insere mantendo o vetor ordenado do melhor para o pior.
 * Retorna a posição (1 a 10) em que o resultado ficou, ou 0 se ele não
 * foi bom o bastante para entrar no top 10. */
int inserirNoRanking(Ranking *r, const char *nome, int tentativas, int nivel)
{
    Jogador novo;
    int pos;

    strncpy(novo.nome, nome, TAM_NOME - 1);
    novo.nome[TAM_NOME - 1] = '\0';
    novo.tentativas = tentativas;
    novo.nivel = nivel;

    /* Ranking cheio e o novo não supera o último: não entra. */
    if (r->quantidade == MAX_RANKING &&
        !melhorQue(&novo, &r->jogadores[MAX_RANKING - 1])) {
        return 0;
    }

    /* Um passo do insertion sort: começa no fim e empurra para a direita
     * quem for pior que o novo. Com o vetor cheio, o último sai. Como o
     * vetor está sempre ordenado, exibir o ranking não exige ordenar. */
    pos = (r->quantidade < MAX_RANKING) ? r->quantidade : MAX_RANKING - 1;
    while (pos > 0 && melhorQue(&novo, &r->jogadores[pos - 1])) {
        r->jogadores[pos] = r->jogadores[pos - 1];
        pos--;
    }
    r->jogadores[pos] = novo;

    if (r->quantidade < MAX_RANKING) {
        r->quantidade++;
    }
    return pos + 1;
}

void exibirRanking(const Ranking *r)
{
    int i;

    printf("\n=========== RANKING DOS HACKERS ===========\n");
    if (r->quantidade == 0) {
        printf("  Ninguem escapou do Cipher ainda.\n");
    } else {
        printf("  %-3s %-26s %-11s %s\n", "#", "Nome", "Tentativas", "Nivel");
        for (i = 0; i < r->quantidade; i++) {
            printf("  %-3d %-26s %-11d %s\n", i + 1, r->jogadores[i].nome,
                   r->jogadores[i].tentativas, nomeDoNivel(r->jogadores[i].nivel));
        }
    }
    printf("===========================================\n");
}

/* Formato do arquivo: uma linha por jogador, "tentativas nivel nome".
 * O nome fica por último para poder ter espaços (lido com %49[^\n]). */
int carregarRanking(Ranking *r, const char *caminho)
{
    FILE *f;
    char nome[TAM_NOME];
    int tentativas;
    int nivel;

    inicializarRanking(r);
    f = fopen(caminho, "r");
    if (f == NULL) {
        return 0; /* primeira execução: o arquivo ainda não existe */
    }

    /* Passa por inserirNoRanking para reordenar e ignorar linhas
     * inválidas, caso o arquivo tenha sido editado à mão. */
    while (fscanf(f, "%d %d %49[^\n]", &tentativas, &nivel, nome) == 3) {
        if (tentativas > 0 && nivel >= NIVEL_FACIL && nivel <= NIVEL_DIFICIL) {
            inserirNoRanking(r, nome, tentativas, nivel);
        }
    }
    fclose(f);
    return 1;
}

int salvarRanking(const Ranking *r, const char *caminho)
{
    FILE *f;
    int i;

    f = fopen(caminho, "w");
    if (f == NULL) {
        return 0;
    }
    for (i = 0; i < r->quantidade; i++) {
        fprintf(f, "%d %d %s\n", r->jogadores[i].tentativas,
                r->jogadores[i].nivel, r->jogadores[i].nome);
    }
    fclose(f);
    return 1;
}

/* ===================================================================
 * 4. DIFICULDADE E TERMOMETRO QUENTE/FRIO
 * =================================================================== */

/* Pergunta o nível e preenche *d. Retorna 0 se a entrada terminar. */
int escolherDificuldade(Dificuldade *d)
{
    int opcao;

    printf("\nNivel de seguranca do terminal:\n");
    printf("  1 - Facil   (1 a 100)\n");
    printf("  2 - Medio   (1 a 1000)\n");
    printf("  3 - Dificil (1 a 10000)\n");
    opcao = lerInteiro("Escolha: ", 1, 3);
    if (opcao == ENTRADA_FIM) {
        return 0;
    }

    d->nivel = opcao;
    d->limite = (opcao == NIVEL_FACIL) ? 100 : (opcao == NIVEL_MEDIO) ? 1000 : 10000;
    /* A busca binária descarta metade do intervalo a cada chute, então no
     * pior caso precisa de ceil(log2(n)) chutes: 7, 10 e 14. */
    d->maxTentativas = (int)ceil(log2((double)d->limite));
    return 1;
}

/* Escolhe cor e rótulo pela distância relativa ao tamanho do intervalo,
 * para que "quente" signifique o mesmo em qualquer nível. Os resultados
 * voltam pelos ponteiros cor e rotulo. */
void classificarTemperatura(int palpite, int secreto, int limite,
                            const char **cor, const char **rotulo)
{
    double proporcao = fabs((double)(palpite - secreto)) / limite;

    if (palpite == secreto)     { *cor = COR_VERDE;    *rotulo = "ACERTOU"; }
    else if (proporcao <= 0.02) { *cor = COR_VERMELHO; *rotulo = "fervendo"; }
    else if (proporcao <= 0.05) { *cor = COR_LARANJA;  *rotulo = "quente"; }
    else if (proporcao <= 0.15) { *cor = COR_AMARELO;  *rotulo = "morno"; }
    else if (proporcao <= 0.30) { *cor = COR_CIANO;    *rotulo = "frio"; }
    else                        { *cor = COR_AZUL;     *rotulo = "congelando"; }
}

void exibirHistorico(const int *historico, int quantidade, int secreto, int limite)
{
    int i;
    const char *cor;
    const char *rotulo;

    if (quantidade == 0) {
        return;
    }
    printf("  Historico:");
    for (i = 0; i < quantidade; i++) {
        classificarTemperatura(historico[i], secreto, limite, &cor, &rotulo);
        printf(" %s%d(%s)%s", cor, historico[i], rotulo, COR_RESET);
    }
    printf("\n");
}

/* ===================================================================
 * 5. MODOS DE JOGO
 * =================================================================== */

void registrarVitoria(Ranking *ranking, int tentativas, int nivel)
{
    char nome[TAM_NOME];
    int posicao;

    printf(COR_VERDE "\n>>> ACESSO CONCEDIDO em %d tentativa(s)! Voce escapou do Cipher. <<<\n"
           COR_RESET, tentativas);
    lerTexto("Digite seu nome de hacker: ", nome, TAM_NOME);

    posicao = inserirNoRanking(ranking, nome, tentativas, nivel);
    if (posicao > 0) {
        printf("Voce entrou no ranking na posicao %d!\n", posicao);
        if (!salvarRanking(ranking, ARQUIVO_RANKING)) {
            printf("Aviso: nao foi possivel salvar %s.\n", ARQUIVO_RANKING);
        }
    } else {
        printf("Boa, mas nao foi suficiente para o top %d.\n", MAX_RANKING);
    }
}

/* Modo 1: o humano adivinha o número sorteado. */
void modoHumano(Ranking *ranking)
{
    Dificuldade d;
    int *historico;   /* palpites já feitos, na ordem */
    char prompt[80];
    int secreto, palpite = 0, tentativas = 0, venceu = 0;

    if (!escolherDificuldade(&d)) {
        return;
    }
    /* O histórico usa malloc porque o tamanho só é conhecido depois de
     * escolher o nível (7, 10 ou 14 posições). É liberado no fim. */
    historico = malloc((size_t)d.maxTentativas * sizeof *historico);
    if (historico == NULL) {
        printf("Erro: memoria insuficiente.\n");
        return;
    }

    secreto = rand() % d.limite + 1;
    printf("\n[CIPHER] Codigo de acesso entre 1 e %d. Voce tem %d tentativas.\n",
           d.limite, d.maxTentativas);

    do {
        exibirHistorico(historico, tentativas, secreto, d.limite);
        sprintf(prompt, "Tentativa %d/%d - seu palpite: ", tentativas + 1, d.maxTentativas);
        palpite = lerInteiro(prompt, 1, d.limite);
        if (palpite == ENTRADA_FIM) {
            break;
        }
        historico[tentativas++] = palpite;

        if (palpite == secreto) {
            venceu = 1;
        } else {
            printf("  O codigo e %s que %d.\n", palpite < secreto ? "MAIOR" : "MENOR", palpite);
        }
    } while (!venceu && tentativas < d.maxTentativas);

    if (venceu) {
        registrarVitoria(ranking, tentativas, d.nivel);
    } else if (palpite != ENTRADA_FIM) {
        exibirHistorico(historico, tentativas, secreto, d.limite);
        printf(COR_VERMELHO "\n>>> ACESSO NEGADO. O codigo era %d. O Cipher venceu desta vez. <<<\n"
               COR_RESET, secreto);
    }
    free(historico);
}

/* Modo 2: o computador adivinha usando busca binária. */
void modoIA(void)
{
    Dificuldade d;
    int inicio = 1, fim, meio, chutes = 0, resposta;

    if (!escolherDificuldade(&d)) {
        return;
    }
    fim = d.limite;
    printf("\nPense em um numero entre 1 e %d. Agora EU vou hackear VOCE.\n", d.limite);
    printf("Responda: > (seu numero e maior), < (menor) ou = (acertei).\n");

    /* [inicio, fim] é o intervalo onde o número ainda pode estar. Cada
     * resposta descarta metade dele: nunca há força bruta (1, 2, 3...). */
    while (inicio <= fim) {
        meio = inicio + (fim - inicio) / 2; /* evita overflow de inicio+fim */
        chutes++;
        printf("\nChute %d: o numero e %d?\n", chutes, meio);
        resposta = lerSimbolo("Sua resposta (>, < ou =): ", "<>=");
        if (resposta == ENTRADA_FIM) {
            return;
        }

        if (resposta == '=') {
            printf(COR_VERDE "\nAcertei em %d chute(s)! (limite teorico: %d)\n" COR_RESET,
                   chutes, d.maxTentativas);
            if (chutes > d.maxTentativas) {
                printf("Passou do limite: algo esta errado na busca!\n");
            }
            return;
        }
        if (resposta == '>') {
            inicio = meio + 1;
        } else {
            fim = meio - 1;
        }
    }
    /* O intervalo ficou vazio: nenhum número satisfaz todas as respostas. */
    printf(COR_VERMELHO "\nSuas respostas se contradizem: nenhum numero entre 1 e %d"
           " satisfaz todas elas. Tentando me enganar?\n" COR_RESET, d.limite);
}

/* ===================================================================
 * 6. MENU E MAIN
 * =================================================================== */

void exibirAbertura(void)
{
    printf("=============================================\n");
    printf("  Voce foi capturado pelo vilao CIPHER.\n");
    printf("  Hackeie o terminal dele para escapar.\n");
    printf("=============================================\n");
}

int exibirMenu(void)
{
    printf("\n--- TERMINAL DO CIPHER ---\n");
    printf("1 - Jogar (voce adivinha)\n");
    printf("2 - Modo IA (o computador adivinha)\n");
    printf("3 - Ver ranking\n");
    printf("0 - Sair\n");
    return lerInteiro("Opcao: ", 0, 3);
}

int main(void)
{
    /* O ranking vive na pilha de main e é passado por ponteiro às funções
     * que precisam dele: não há vetor global. */
    Ranking ranking;
    int opcao;

    srand((unsigned)time(NULL));
    carregarRanking(&ranking, ARQUIVO_RANKING);
    exibirAbertura();

    do {
        opcao = exibirMenu();
        switch (opcao) {
        case 1:
            modoHumano(&ranking);
            break;
        case 2:
            modoIA();
            break;
        case 3:
            exibirRanking(&ranking);
            break;
        default: /* 0 ou fim da entrada */
            printf("\nDesconectando do terminal...\n");
            break;
        }
    } while (opcao != 0 && opcao != ENTRADA_FIM);

    return 0;
}
