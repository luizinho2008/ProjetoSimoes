// Compilar no Linux/macOS:
// gcc JogoPF.c -O2 -o JogoPF -Wall

#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <termios.h>
#include <unistd.h>

#define LARGURA 40
#define ALTURA 30
#define TAM_TELA (LARGURA * ALTURA) // 1200
#define TAM_MEM 32768
#define MAX_POLICIAIS 10
#define PILHA_MAX 256

// Registradores e pilha simulados
static int reg[8] = {0};
static int mem[TAM_MEM] = {0};
static int pilha[PILHA_MAX] = {0};
static int sp = PILHA_MAX;

// Flags de comparacao e aritmetica
static int flag_eq = 0;
static int flag_ne = 0;
static int flag_gr = 0;
static int flag_le = 0;
static int flag_z  = 0;
static int flag_nz = 0;

// Buffer de video e controle de execucao
static int videoMem[TAM_TELA] = {0};
static int telaSuja = 1;
static int halted = 0;
static int sairJogo = 0;
static int reiniciarJogo = 0;

// Strings constantes
static const char STR_TITULO[]        = "Ajude Flavio Bolsonaro a fugir da PF";
static const char STR_CAPTURADO[]     = "VOCE FOI CAPTURADO!";
static const char STR_LABEL_MOEDAS[]  = "MOEDAS:";
static const char STR_LABEL_VORCARO[] = "BENCA VORCARO PAI TE AMA";
static const char STR_PERGUNTA[]      = "VOCE DESEJA JOGAR NOVAMENTE? (S/N)";
static const char STR_AGRADECIMENTO[] = "OBRIGADO POR JOGAR! LULA 13";

// Enderecos simbolicos na memoria simulada
enum {
    ADDR_POS_F = 100,
    ADDR_POS_F_ANT,
    ADDR_LINHA_F,
    ADDR_COLUNA_F,
    ADDR_QTD_POLICIAIS,
    ADDR_CONTADOR_F,
    ADDR_CONTADOR_LENTO_F,
    ADDR_CONTADOR_PF,
    ADDR_CONTADOR_LENTO_PF,
    ADDR_VELOCIDADE_PF,
    ADDR_POS_DINHEIRO,
    ADDR_DINHEIRO_ATIVO,
    ADDR_CONTADOR_SPAWN,
    ADDR_SEMENTE,
    ADDR_MOEDA_DEZENA,
    ADDR_MOEDA_UNIDADE,

    ADDR_POS_P     = 200, // 10 posicoes (200..209)
    ADDR_POS_P_ANT = 220, // 10 posicoes (220..229)
    ADDR_LINHA_P   = 240, // 10 posicoes (240..249)
    ADDR_COLUNA_P  = 260, // 10 posicoes (260..269)

    ADDR_STR_TITULO        = 1000,
    ADDR_STR_CAPTURADO     = 1100,
    ADDR_STR_LABEL_MOEDAS  = 1200,
    ADDR_STR_LABEL_VORCARO = 1300,
    ADDR_STR_PERGUNTA      = 1400,
    ADDR_STR_AGRADECIMENTO = 1500
};

// --- Camada de terminal, teclado e video ---
static struct termios orig_termios;
static int terminal_configurado = 0;

static void restaurar_terminal(void) {
    if (terminal_configurado) {
        printf("\x1b[?25h\x1b[0m\n");
        fflush(stdout);
        tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
        terminal_configurado = 0;
    }
}

static void configurar_terminal(void) {
    if (!terminal_configurado) {
        tcgetattr(STDIN_FILENO, &orig_termios);
        atexit(restaurar_terminal);

        struct termios raw = orig_termios;
        raw.c_lflag &= ~(ICANON | ECHO);
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
        printf("\x1b[?25l");
        terminal_configurado = 1;
    }
}

static int inchar_hardware(void) {
    int oldf = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, oldf | O_NONBLOCK);

    unsigned char ch = 0;
    ssize_t n = read(STDIN_FILENO, &ch, 1);

    fcntl(STDIN_FILENO, F_SETFL, oldf);

    if (n <= 0) {
        return 255;
    }
    return (int)ch;
}

static const char *cor_ansi(int attr) {
    int cor = attr & 0xFF00;
    if (cor == 256)  return "\x1b[34m";
    if (cor == 2304) return "\x1b[33m";
    if (cor == 2560) return "\x1b[92m";
    if (cor == 2816) return "\x1b[93m";
    return "\x1b[0m";
}

static void renderiza_ecra(void) {
    if (!telaSuja) {
        return;
    }
    printf("\x1b[H");
    for (int lin = 0; lin < ALTURA; lin++) {
        for (int col = 0; col < LARGURA; col++) {
            int idx = lin * LARGURA + col;
            int val = videoMem[idx];
            char c = (char)(val & 0x7F);
            if (c < 32 || c > 126) {
                c = ' ';
            }
            if ((val & 0xFF00) != 0) {
                printf("%s%c\x1b[0m", cor_ansi(val), c);
            } else {
                putchar(c);
            }
        }
        putchar('\n');
    }
    printf("Controles: WASD para mover | Q para sair\n");
    fflush(stdout);
    telaSuja = 0;
}

static void outchar_hardware(int valor, int pos) {
    if (pos >= 0 && pos < TAM_TELA) {
        if (videoMem[pos] != valor) {
            videoMem[pos] = valor;
            telaSuja = 1;
        }
    }
}

static void carrega_string_mem(int addr, const char *s) {
    int i = 0;
    do {
        mem[addr + i] = (int)(unsigned char)s[i];
        i++;
    } while (s[i - 1] != '\0');
}

// --- Macros de instrucoes Assembly ---
#define ATUALIZA_ZERO(val) do { \
    int _v = (val); \
    flag_z  = (_v == 0) ? 1 : 0; \
    flag_nz = (_v != 0) ? 1 : 0; \
} while (0)

#define LOADN(rx, nr) do { \
    reg[(rx)] = (nr); \
} while (0)

#define LOAD(rx, addr) do { \
    reg[(rx)] = mem[(addr)]; \
} while (0)

#define STORE(addr, rx) do { \
    mem[(addr)] = reg[(rx)]; \
} while (0)

#define LOADI(rx, ry) do { \
    reg[(rx)] = mem[reg[(ry)]]; \
} while (0)

#define STOREI(rx, ry) do { \
    mem[reg[(rx)]] = reg[(ry)]; \
} while (0)

#define MOV(rx, ry) do { \
    reg[(rx)] = reg[(ry)]; \
} while (0)

#define ADD(rx, ry, rz) do { \
    int _res = reg[(ry)] + reg[(rz)]; \
    reg[(rx)] = _res; \
    ATUALIZA_ZERO(_res); \
} while (0)

#define SUB(rx, ry, rz) do { \
    int _res = reg[(ry)] - reg[(rz)]; \
    reg[(rx)] = _res; \
    ATUALIZA_ZERO(_res); \
} while (0)

#define INC(rx) do { \
    reg[(rx)]++; \
    ATUALIZA_ZERO(reg[(rx)]); \
} while (0)

#define DEC(rx) do { \
    reg[(rx)]--; \
    ATUALIZA_ZERO(reg[(rx)]); \
} while (0)

#define CMP(rx, ry) do { \
    int _a = reg[(rx)]; \
    int _b = reg[(ry)]; \
    flag_eq = (_a == _b) ? 1 : 0; \
    flag_ne = (_a != _b) ? 1 : 0; \
    flag_gr = (_a >  _b) ? 1 : 0; \
    flag_le = (_a <= _b) ? 1 : 0; \
    ATUALIZA_ZERO(_a - _b); \
} while (0)

#define PUSH(rx) do { \
    if (sp > 0) { \
        sp--; \
        pilha[sp] = reg[(rx)]; \
    } \
} while (0)

#define POP(rx) do { \
    if (sp < PILHA_MAX) { \
        reg[(rx)] = pilha[sp]; \
        sp++; \
    } \
} while (0)

#define INCHAR(rx) do { \
    reg[(rx)] = inchar_hardware(); \
} while (0)

#define OUTCHAR(rx, ry) do { \
    outchar_hardware(reg[(rx)], reg[(ry)]); \
} while (0)

#define HALT() do { \
    halted = 1; \
} while (0)

// --- Sub-rotinas em estilo Assembly ---

static void ImprimeStr(void);
static void LimpaTela(void);
static void Moldura(void);
static void DesenhaTitulo(void);
static void LeTeclado(void);
static void Cima(void);
static void Baixo(void);
static void Esquerda(void);
static void Direita(void);
static void PosicaoOcupadaPF(void);
static void MovimentoPF(void);
static void TentaVertical(void);
static void TentaHorizontalRotina(void);
static void AtualizaPolitico(void);
static void AtualizaPolicia(void);
static void VerificaPosicao(void);
static void DesenhaInicial(void);
static void ControlaDinheiro(void);
static void GeraDinheiro(void);
static void VerificaColeta(void);
static void AdicionaPolicial(void);
static void DesenhaContadorMoedas(void);
static void VerificaCapturaGeral(void);
static void GameOver(void);

static void ImprimeStr(void) {
    PUSH(0);
    PUSH(1);
    PUSH(2);
    PUSH(3);
    PUSH(4);

    LOADN(3, '\0');

ImprimeLoop:
    LOADI(4, 1);
    CMP(4, 3);
    if (flag_eq) goto ImprimeFim;

    ADD(4, 2, 4);
    OUTCHAR(4, 0);

    INC(0);
    INC(1);

    goto ImprimeLoop;

ImprimeFim:
    POP(4);
    POP(3);
    POP(2);
    POP(1);
    POP(0);
}

static void LimpaTela(void) {
    PUSH(0);
    PUSH(1);
    PUSH(2);

    LOADN(0, ' ');
    LOADN(1, 0);
    LOADN(2, 1200);

LimpaLoop:
    OUTCHAR(0, 1);
    INC(1);
    DEC(2);
    if (flag_nz) goto LimpaLoop;

    POP(2);
    POP(1);
    POP(0);
}

static void Moldura(void) {
    PUSH(0);
    PUSH(1);
    PUSH(2);
    PUSH(3);

    LOADN(0, '*');

    LOADN(1, 0);
    LOADN(2, 40);
MolduraSuperior:
    OUTCHAR(0, 1);
    INC(1);
    DEC(2);
    if (flag_nz) goto MolduraSuperior;

    LOADN(1, 1160);
    LOADN(2, 40);
MolduraInferior:
    OUTCHAR(0, 1);
    INC(1);
    DEC(2);
    if (flag_nz) goto MolduraInferior;

    LOADN(1, 40);
    LOADN(2, 28);
MolduraLaterais:
    OUTCHAR(0, 1);

    LOADN(3, 39);
    ADD(3, 3, 1);
    OUTCHAR(0, 3);

    LOADN(3, 40);
    ADD(1, 1, 3);

    DEC(2);
    if (flag_nz) goto MolduraLaterais;

    POP(3);
    POP(2);
    POP(1);
    POP(0);
}

static void DesenhaTitulo(void) {
    PUSH(0);
    PUSH(1);
    PUSH(2);

    LOADN(0, 1);
    LOADN(1, ADDR_STR_TITULO);
    LOADN(2, 2304);

    ImprimeStr();

    POP(2);
    POP(1);
    POP(0);
}

static void LeTeclado(void) {
    PUSH(0);
    PUSH(1);

    INCHAR(0);

    LOADN(1, 'w');
    CMP(0, 1);
    if (flag_eq) goto TeclaCima;

    LOADN(1, 'W');
    CMP(0, 1);
    if (flag_eq) goto TeclaCima;

    LOADN(1, 's');
    CMP(0, 1);
    if (flag_eq) goto TeclaBaixo;

    LOADN(1, 'S');
    CMP(0, 1);
    if (flag_eq) goto TeclaBaixo;

    LOADN(1, 'a');
    CMP(0, 1);
    if (flag_eq) goto TeclaEsquerda;

    LOADN(1, 'A');
    CMP(0, 1);
    if (flag_eq) goto TeclaEsquerda;

    LOADN(1, 'd');
    CMP(0, 1);
    if (flag_eq) goto TeclaDireita;

    LOADN(1, 'D');
    CMP(0, 1);
    if (flag_eq) goto TeclaDireita;

    LOADN(1, 'q');
    CMP(0, 1);
    if (flag_eq) goto TeclaSair;

    LOADN(1, 'Q');
    CMP(0, 1);
    if (flag_eq) goto TeclaSair;

    goto FimTeclado;

TeclaCima:
    Cima();
    goto FimTeclado;

TeclaBaixo:
    Baixo();
    goto FimTeclado;

TeclaEsquerda:
    Esquerda();
    goto FimTeclado;

TeclaDireita:
    Direita();
    goto FimTeclado;

TeclaSair:
    sairJogo = 1;
    goto FimTeclado;

FimTeclado:
    POP(1);
    POP(0);
}

static void Cima(void) {
    PUSH(0);
    PUSH(1);

    LOAD(0, ADDR_LINHA_F);
    LOADN(1, 1);
    CMP(0, 1);
    if (flag_eq) goto FimMoveF;

    DEC(0);
    STORE(ADDR_LINHA_F, 0);

    LOAD(0, ADDR_POS_F);
    LOADN(1, 40);
    SUB(0, 0, 1);
    STORE(ADDR_POS_F, 0);

    AtualizaPolitico();

FimMoveF:
    POP(1);
    POP(0);
}

static void Baixo(void) {
    PUSH(0);
    PUSH(1);

    LOAD(0, ADDR_LINHA_F);
    LOADN(1, 28);
    CMP(0, 1);
    if (flag_eq) goto FimBaixoF;

    INC(0);
    STORE(ADDR_LINHA_F, 0);

    LOAD(0, ADDR_POS_F);
    LOADN(1, 40);
    ADD(0, 0, 1);
    STORE(ADDR_POS_F, 0);

    AtualizaPolitico();

FimBaixoF:
    POP(1);
    POP(0);
}

static void Esquerda(void) {
    PUSH(0);
    PUSH(1);

    LOAD(0, ADDR_COLUNA_F);
    LOADN(1, 1);
    CMP(0, 1);
    if (flag_eq) goto FimEsquerdaF;

    DEC(0);
    STORE(ADDR_COLUNA_F, 0);

    LOAD(0, ADDR_POS_F);
    DEC(0);
    STORE(ADDR_POS_F, 0);

    AtualizaPolitico();

FimEsquerdaF:
    POP(1);
    POP(0);
}

static void Direita(void) {
    PUSH(0);
    PUSH(1);

    LOAD(0, ADDR_COLUNA_F);
    LOADN(1, 38);
    CMP(0, 1);
    if (flag_eq) goto FimDireitaF;

    INC(0);
    STORE(ADDR_COLUNA_F, 0);

    LOAD(0, ADDR_POS_F);
    INC(0);
    STORE(ADDR_POS_F, 0);

    AtualizaPolitico();

FimDireitaF:
    POP(1);
    POP(0);
}

// Entrada: r0 = posicao candidata, r6 = indice do policial atual
// Saida: r0 = 1 se ocupada, 0 se livre
static void PosicaoOcupadaPF(void) {
    PUSH(1);
    PUSH(2);
    PUSH(3);
    PUSH(4);

    LOAD(2, ADDR_QTD_POLICIAIS);
    LOADN(3, 0);

LoopOcupada:
    CMP(3, 2);
    if (flag_eq) goto PosicaoLivrePF;

    CMP(3, 6);
    if (flag_eq) goto ProxOcupada;

    LOADN(4, ADDR_POS_P);
    ADD(4, 4, 3);
    LOADI(1, 4);

    CMP(0, 1);
    if (flag_eq) goto PosicaoEmUsoPF;

ProxOcupada:
    INC(3);
    goto LoopOcupada;

PosicaoEmUsoPF:
    LOADN(0, 1);
    POP(4);
    POP(3);
    POP(2);
    POP(1);
    return;

PosicaoLivrePF:
    LOADN(0, 0);
    POP(4);
    POP(3);
    POP(2);
    POP(1);
}

static void MovimentoPF(void) {
    PUSH(0);
    PUSH(1);
    PUSH(2);
    PUSH(3);
    PUSH(4);
    PUSH(5);
    PUSH(6);

    LOAD(5, ADDR_QTD_POLICIAIS);
    LOADN(6, 0);

LoopMovimentoPF:
    CMP(6, 5);
    if (flag_eq) goto FimTodosMovimentosPF;

    LOADN(4, ADDR_LINHA_P);
    ADD(4, 4, 6);
    LOADI(0, 4);

    LOAD(1, ADDR_LINHA_F);
    CMP(0, 1);
    if (flag_gr) goto DistVertPMaior;

    SUB(2, 1, 0);
    goto CalcDistHoriz;

DistVertPMaior:
    SUB(2, 0, 1);

CalcDistHoriz:
    LOADN(4, ADDR_COLUNA_P);
    ADD(4, 4, 6);
    LOADI(0, 4);

    LOAD(1, ADDR_COLUNA_F);
    CMP(0, 1);
    if (flag_gr) goto DistHorizPMaior;

    SUB(3, 1, 0);
    goto EscolheEixoPF;

DistHorizPMaior:
    SUB(3, 0, 1);

EscolheEixoPF:
    CMP(3, 2);
    if (flag_gr) goto TentaHorizontal;

    TentaVertical();
    LOADN(1, 0);
    CMP(0, 1);
    if (flag_ne) goto ProximoMovimentoPF;

    TentaHorizontalRotina();
    goto ProximoMovimentoPF;

TentaHorizontal:
    TentaHorizontalRotina();
    LOADN(1, 0);
    CMP(0, 1);
    if (flag_ne) goto ProximoMovimentoPF;

    TentaVertical();

ProximoMovimentoPF:
    INC(6);
    goto LoopMovimentoPF;

FimTodosMovimentosPF:
    POP(6);
    POP(5);
    POP(4);
    POP(3);
    POP(2);
    POP(1);
    POP(0);
}

static void TentaVertical(void) {
    PUSH(1);
    PUSH(2);
    PUSH(3);
    PUSH(4);

    LOADN(3, ADDR_LINHA_P);
    ADD(3, 3, 6);
    LOADI(0, 3);

    LOAD(1, ADDR_LINHA_F);
    CMP(0, 1);
    if (flag_eq) goto SemMovVertical;
    if (flag_gr) goto SobePF;

    LOADN(2, 28);
    CMP(0, 2);
    if (flag_eq) goto SemMovVertical;

    INC(0);
    MOV(4, 0);

    LOADN(3, ADDR_POS_P);
    ADD(3, 3, 6);
    LOADI(0, 3);
    LOADN(1, 40);
    ADD(0, 0, 1);

    PUSH(0);
    PosicaoOcupadaPF();
    LOADN(1, 0);
    CMP(0, 1);
    POP(0);
    if (flag_ne) goto SemMovVertical;

    STOREI(3, 0);
    LOADN(3, ADDR_LINHA_P);
    ADD(3, 3, 6);
    STOREI(3, 4);

    LOADN(0, 1);
    POP(4);
    POP(3);
    POP(2);
    POP(1);
    return;

SobePF:
    LOADN(2, 1);
    CMP(0, 2);
    if (flag_eq) goto SemMovVertical;

    DEC(0);
    MOV(4, 0);

    LOADN(3, ADDR_POS_P);
    ADD(3, 3, 6);
    LOADI(0, 3);
    LOADN(1, 40);
    SUB(0, 0, 1);

    PUSH(0);
    PosicaoOcupadaPF();
    LOADN(1, 0);
    CMP(0, 1);
    POP(0);
    if (flag_ne) goto SemMovVertical;

    STOREI(3, 0);
    LOADN(3, ADDR_LINHA_P);
    ADD(3, 3, 6);
    STOREI(3, 4);

    LOADN(0, 1);
    POP(4);
    POP(3);
    POP(2);
    POP(1);
    return;

SemMovVertical:
    LOADN(0, 0);
    POP(4);
    POP(3);
    POP(2);
    POP(1);
}

static void TentaHorizontalRotina(void) {
    PUSH(1);
    PUSH(2);
    PUSH(3);
    PUSH(4);

    LOADN(3, ADDR_COLUNA_P);
    ADD(3, 3, 6);
    LOADI(0, 3);

    LOAD(1, ADDR_COLUNA_F);
    CMP(0, 1);
    if (flag_eq) goto SemMovHorizontal;
    if (flag_gr) goto EsquerdaPF;

    LOADN(2, 38);
    CMP(0, 2);
    if (flag_eq) goto SemMovHorizontal;

    INC(0);
    MOV(4, 0);

    LOADN(3, ADDR_POS_P);
    ADD(3, 3, 6);
    LOADI(0, 3);
    INC(0);

    PUSH(0);
    PosicaoOcupadaPF();
    LOADN(1, 0);
    CMP(0, 1);
    POP(0);
    if (flag_ne) goto SemMovHorizontal;

    STOREI(3, 0);
    LOADN(3, ADDR_COLUNA_P);
    ADD(3, 3, 6);
    STOREI(3, 4);

    LOADN(0, 1);
    POP(4);
    POP(3);
    POP(2);
    POP(1);
    return;

EsquerdaPF:
    LOADN(2, 1);
    CMP(0, 2);
    if (flag_eq) goto SemMovHorizontal;

    DEC(0);
    MOV(4, 0);

    LOADN(3, ADDR_POS_P);
    ADD(3, 3, 6);
    LOADI(0, 3);
    DEC(0);

    PUSH(0);
    PosicaoOcupadaPF();
    LOADN(1, 0);
    CMP(0, 1);
    POP(0);
    if (flag_ne) goto SemMovHorizontal;

    STOREI(3, 0);
    LOADN(3, ADDR_COLUNA_P);
    ADD(3, 3, 6);
    STOREI(3, 4);

    LOADN(0, 1);
    POP(4);
    POP(3);
    POP(2);
    POP(1);
    return;

SemMovHorizontal:
    LOADN(0, 0);
    POP(4);
    POP(3);
    POP(2);
    POP(1);
}

static void AtualizaPolitico(void) {
    PUSH(0);
    PUSH(1);

    LOAD(1, ADDR_POS_F_ANT);
    VerificaPosicao();

    VerificaColeta();
    if (halted) goto FimAtualizaPolitico;

    LOADN(0, 'F');
    LOAD(1, ADDR_POS_F);
    OUTCHAR(0, 1);

    LOAD(0, ADDR_POS_F);
    STORE(ADDR_POS_F_ANT, 0);

FimAtualizaPolitico:
    POP(1);
    POP(0);
}

static void AtualizaPolicia(void) {
    PUSH(0);
    PUSH(1);
    PUSH(2);
    PUSH(3);
    PUSH(4);

    LOAD(2, ADDR_QTD_POLICIAIS);
    LOADN(3, 0);

LoopApagaP:
    CMP(3, 2);
    if (flag_eq) goto IniciaDesenhoP;

    LOADN(4, ADDR_POS_P_ANT);
    ADD(4, 4, 3);
    LOADI(1, 4);
    VerificaPosicao();

    INC(3);
    goto LoopApagaP;

IniciaDesenhoP:
    LOADN(3, 0);

LoopDesenhaP:
    CMP(3, 2);
    if (flag_eq) goto SaiAtualizaP;

    LOAD(0, ADDR_POS_F);
    LOADN(4, ADDR_POS_P);
    ADD(4, 4, 3);
    LOADI(1, 4);
    CMP(0, 1);
    if (flag_eq) goto SaiAtualizaP;

    LOADN(0, 'P');
    OUTCHAR(0, 1);

    LOADN(4, ADDR_POS_P_ANT);
    ADD(4, 4, 3);
    STOREI(4, 1);

    INC(3);
    goto LoopDesenhaP;

SaiAtualizaP:
    POP(4);
    POP(3);
    POP(2);
    POP(1);
    POP(0);
}

static void VerificaPosicao(void) {
    PUSH(0);
    PUSH(2);
    PUSH(3);

    LOADN(3, 0);
    ADD(3, 3, 1);

    LOADN(2, 40);
    CMP(3, 2);
    if (flag_le) goto NaoApagaPos;

    LOADN(2, 1160);
    CMP(3, 2);
    if (flag_gr) goto NaoApagaPos;

VerificaColunaPos:
    LOADN(2, 40);
    CMP(3, 2);
    if (flag_le) goto TestaColunaPos;

    SUB(3, 3, 2);
    goto VerificaColunaPos;

TestaColunaPos:
    LOADN(2, 0);
    CMP(3, 2);
    if (flag_eq) goto NaoApagaPos;

    LOADN(2, 39);
    CMP(3, 2);
    if (flag_eq) goto NaoApagaPos;

    LOADN(0, ' ');
    OUTCHAR(0, 1);

    LOAD(0, ADDR_DINHEIRO_ATIVO);
    LOADN(2, 1);
    CMP(0, 2);
    if (flag_ne) goto NaoApagaPos;

    LOAD(0, ADDR_POS_DINHEIRO);
    CMP(0, 1);
    if (flag_ne) goto NaoApagaPos;

    LOADN(0, '$');
    LOADN(2, 2560);
    ADD(0, 0, 2);
    OUTCHAR(0, 1);

NaoApagaPos:
    POP(3);
    POP(2);
    POP(0);
}

static void DesenhaInicial(void) {
    PUSH(0);
    PUSH(1);
    PUSH(2);

    LOADN(0, 'F');
    LOAD(1, ADDR_POS_F);
    OUTCHAR(0, 1);

    LOADN(0, 'P');
    LOADN(2, ADDR_POS_P);
    LOADI(1, 2);
    OUTCHAR(0, 1);

    POP(2);
    POP(1);
    POP(0);
}

static void ControlaDinheiro(void) {
    PUSH(0);
    PUSH(1);

    LOAD(0, ADDR_DINHEIRO_ATIVO);
    LOADN(1, 1);
    CMP(0, 1);
    if (flag_eq) goto FimControleDinheiro;

    LOAD(0, ADDR_CONTADOR_SPAWN);
    INC(0);
    STORE(ADDR_CONTADOR_SPAWN, 0);

    LOADN(1, 1500);
    CMP(0, 1);
    if (flag_ne) goto FimControleDinheiro;

    LOADN(0, 0);
    STORE(ADDR_CONTADOR_SPAWN, 0);

    GeraDinheiro();

FimControleDinheiro:
    POP(1);
    POP(0);
}

static void GeraDinheiro(void) {
    PUSH(0);
    PUSH(1);
    PUSH(2);
    PUSH(3);
    PUSH(4);
    PUSH(5);

    LOADN(5, 32);

TentativaMoeda:
    LOAD(0, ADDR_SEMENTE);
    LOADN(1, 137);
    ADD(0, 0, 1);

    LOADN(1, 1063);
    CMP(0, 1);
    if (flag_le) goto SementeOK;

    LOADN(1, 1064);
    SUB(0, 0, 1);

SementeOK:
    STORE(ADDR_SEMENTE, 0);

    LOADN(2, 0);
CalculaLinha:
    LOADN(1, 38);
    CMP(0, 1);
    if (flag_le) goto CalculaPosicao;

    SUB(0, 0, 1);
    INC(2);
    goto CalculaLinha;

CalculaPosicao:
    INC(0);
    INC(2);

    LOADN(1, 0);
    LOADN(3, 0);
    LOADN(4, 40);
MultiplicaLinha:
    CMP(3, 2);
    if (flag_eq) goto FinalizaPosicao;

    ADD(1, 1, 4);
    INC(3);
    goto MultiplicaLinha;

FinalizaPosicao:
    ADD(1, 1, 0);
    STORE(ADDR_POS_DINHEIRO, 1);

    LOAD(0, ADDR_POS_F);
    CMP(0, 1);
    if (flag_eq) goto ProximaTentativaMoeda;

    LOAD(2, ADDR_QTD_POLICIAIS);
    LOADN(3, 0);
VerificaColisaoMoedaP:
    CMP(3, 2);
    if (flag_eq) goto MoedaPosicaoLivre;

    LOADN(4, ADDR_POS_P);
    ADD(4, 4, 3);
    LOADI(0, 4);
    CMP(0, 1);
    if (flag_eq) goto ProximaTentativaMoeda;

    INC(3);
    goto VerificaColisaoMoedaP;

MoedaPosicaoLivre:
    LOADN(0, 1);
    STORE(ADDR_DINHEIRO_ATIVO, 0);

    LOADN(0, '$');
    LOADN(2, 2560);
    ADD(0, 0, 2);

    LOAD(1, ADDR_POS_DINHEIRO);
    OUTCHAR(0, 1);

    goto FimGeraDinheiro;

ProximaTentativaMoeda:
    DEC(5);
    if (flag_nz) goto TentativaMoeda;

    LOADN(0, 0);
    STORE(ADDR_DINHEIRO_ATIVO, 0);

FimGeraDinheiro:
    POP(5);
    POP(4);
    POP(3);
    POP(2);
    POP(1);
    POP(0);
}

static void VerificaColeta(void) {
    PUSH(0);
    PUSH(1);

    LOAD(0, ADDR_DINHEIRO_ATIVO);
    LOADN(1, 1);
    CMP(0, 1);
    if (flag_ne) goto FimColeta;

    LOAD(0, ADDR_POS_F);
    LOAD(1, ADDR_POS_DINHEIRO);
    CMP(0, 1);
    if (flag_ne) goto FimColeta;

    LOADN(0, 0);
    STORE(ADDR_DINHEIRO_ATIVO, 0);

    LOAD(0, ADDR_VELOCIDADE_PF);
    LOADN(1, 300);
    SUB(0, 0, 1);

    LOADN(1, 400);
    CMP(0, 1);
    if (flag_gr) goto SalvaVelocidadePF;
    LOADN(0, 400);

SalvaVelocidadePF:
    STORE(ADDR_VELOCIDADE_PF, 0);

    LOAD(0, ADDR_MOEDA_UNIDADE);
    INC(0);

    LOADN(1, 10);
    CMP(0, 1);
    if (flag_ne) goto AtualizaUnidade;

    LOADN(0, 0);
    STORE(ADDR_MOEDA_UNIDADE, 0);

    LOAD(0, ADDR_MOEDA_DEZENA);
    INC(0);

    LOADN(1, 10);
    CMP(0, 1);
    if (flag_ne) goto AtualizaDezena;

    LOADN(0, 9);
    STORE(ADDR_MOEDA_DEZENA, 0);
    LOADN(0, 9);
    STORE(ADDR_MOEDA_UNIDADE, 0);
    goto AtualizaHUD;

AtualizaDezena:
    STORE(ADDR_MOEDA_DEZENA, 0);
    AdicionaPolicial();
    goto AtualizaHUD;

AtualizaUnidade:
    STORE(ADDR_MOEDA_UNIDADE, 0);

AtualizaHUD:
    DesenhaContadorMoedas();

FimColeta:
    POP(1);
    POP(0);
}

static void AdicionaPolicial(void) {
    PUSH(0);
    PUSH(1);
    PUSH(2);
    PUSH(3);

    LOAD(0, ADDR_QTD_POLICIAIS);
    LOADN(1, 10);
    CMP(0, 1);
    if (flag_eq) goto FimAdicionaPolicial;

    LOAD(1, ADDR_QTD_POLICIAIS);
LoopMod4:
    LOADN(2, 4);
    CMP(1, 2);
    if (flag_le) goto TestaCanto0;
    SUB(1, 1, 2);
    goto LoopMod4;

TestaCanto0:
    LOADN(2, 0);
    CMP(1, 2);
    if (flag_eq) goto CantoSupEsq;
    LOADN(2, 4);
    CMP(1, 2);
    if (flag_eq) goto CantoSupEsq;

    LOADN(2, 1);
    CMP(1, 2);
    if (flag_eq) goto CantoSupDir;

    LOADN(2, 2);
    CMP(1, 2);
    if (flag_eq) goto CantoInfEsq;

    LOADN(1, 28);
    LOADN(2, 38);
    LOADN(3, 1158);
    goto SalvaNovoPolicial;

CantoSupEsq:
    LOADN(1, 1);
    LOADN(2, 1);
    LOADN(3, 41);
    goto SalvaNovoPolicial;

CantoSupDir:
    LOADN(1, 1);
    LOADN(2, 38);
    LOADN(3, 78);
    goto SalvaNovoPolicial;

CantoInfEsq:
    LOADN(1, 28);
    LOADN(2, 1);
    LOADN(3, 1121);

SalvaNovoPolicial:
    LOADN(0, ADDR_LINHA_P);
    LOAD(2, ADDR_QTD_POLICIAIS);
    ADD(0, 0, 2);
    STOREI(0, 1);

    LOADN(0, 41);
    CMP(3, 0);
    if (flag_eq) goto Coluna1;
    LOADN(0, 1121);
    CMP(3, 0);
    if (flag_eq) goto Coluna1;
    LOADN(2, 38);
    goto GravaColunaPos;

Coluna1:
    LOADN(2, 1);

GravaColunaPos:
    LOADN(0, ADDR_COLUNA_P);
    LOAD(1, ADDR_QTD_POLICIAIS);
    ADD(0, 0, 1);
    STOREI(0, 2);

    LOADN(0, ADDR_POS_P);
    ADD(0, 0, 1);
    STOREI(0, 3);

    LOADN(0, ADDR_POS_P_ANT);
    ADD(0, 0, 1);
    STOREI(0, 3);

    LOADN(0, 'P');
    OUTCHAR(0, 3);

    INC(1);
    STORE(ADDR_QTD_POLICIAIS, 1);

FimAdicionaPolicial:
    POP(3);
    POP(2);
    POP(1);
    POP(0);
}

static void DesenhaContadorMoedas(void) {
    PUSH(0);
    PUSH(1);
    PUSH(2);

    LOADN(0, 1162);
    LOADN(1, ADDR_STR_LABEL_MOEDAS);
    LOADN(2, 256);
    ImprimeStr();

    LOAD(0, ADDR_MOEDA_DEZENA);
    LOADN(1, '0');
    ADD(0, 0, 1);
    LOADN(2, 256);
    ADD(0, 0, 2);
    LOADN(1, 1170);
    OUTCHAR(0, 1);

    LOAD(0, ADDR_MOEDA_UNIDADE);
    LOADN(1, '0');
    ADD(0, 0, 1);
    LOADN(2, 256);
    ADD(0, 0, 2);
    LOADN(1, 1171);
    OUTCHAR(0, 1);

    LOADN(0, 1174);
    LOADN(1, ADDR_STR_LABEL_VORCARO);
    LOADN(2, 2816);
    ImprimeStr();

    POP(2);
    POP(1);
    POP(0);
}

static void VerificaCapturaGeral(void) {
    PUSH(0);
    PUSH(1);
    PUSH(2);
    PUSH(3);
    PUSH(4);

    LOAD(0, ADDR_POS_F);
    LOAD(2, ADDR_QTD_POLICIAIS);
    LOADN(3, 0);

LoopCaptura:
    CMP(3, 2);
    if (flag_eq) goto FimVerificaCaptura;

    LOADN(4, ADDR_POS_P);
    ADD(4, 4, 3);
    LOADI(1, 4);

    CMP(0, 1);
    if (flag_eq) {
        GameOver();
        return;
    }

    INC(3);
    goto LoopCaptura;

FimVerificaCaptura:
    POP(4);
    POP(3);
    POP(2);
    POP(1);
    POP(0);
}

static void GameOver(void) {
    LimpaTela();

    LOADN(0, 410);
    LOADN(1, ADDR_STR_CAPTURADO);
    LOADN(2, 2304);
    ImprimeStr();

    LOADN(0, 602);
    LOADN(1, ADDR_STR_PERGUNTA);
    LOADN(2, 2816);
    ImprimeStr();

    telaSuja = 1;
    renderiza_ecra();

AguardaTecla:
    INCHAR(5);

    LOADN(3, 's');
    CMP(3, 5);
    if (flag_eq) goto Reiniciar;

    LOADN(3, 'S');
    CMP(3, 5);
    if (flag_eq) goto Reiniciar;

    LOADN(3, 'n');
    CMP(3, 5);
    if (flag_eq) goto FimDeJogo;

    LOADN(3, 'N');
    CMP(3, 5);
    if (flag_eq) goto FimDeJogo;

    usleep(10000);
    goto AguardaTecla;

Reiniciar:
    reiniciarJogo = 1;
    return;

FimDeJogo:
    LimpaTela();
    LOADN(0, 566);
    LOADN(1, ADDR_STR_AGRADECIMENTO);
    LOADN(2, 2560);
    ImprimeStr();

    telaSuja = 1;
    renderiza_ecra();
    sleep(2);
    HALT();
}

int main(void) {
    configurar_terminal();
    printf("\x1b[2J");

    carrega_string_mem(ADDR_STR_TITULO, STR_TITULO);
    carrega_string_mem(ADDR_STR_CAPTURADO, STR_CAPTURADO);
    carrega_string_mem(ADDR_STR_LABEL_MOEDAS, STR_LABEL_MOEDAS);
    carrega_string_mem(ADDR_STR_LABEL_VORCARO, STR_LABEL_VORCARO);
    carrega_string_mem(ADDR_STR_PERGUNTA, STR_PERGUNTA);
    carrega_string_mem(ADDR_STR_AGRADECIMENTO, STR_AGRADECIMENTO);

main_entry:
    sp = PILHA_MAX;
    reiniciarJogo = 0;

    LimpaTela();
    Moldura();
    DesenhaTitulo();

    LOADN(0, 620);
    STORE(ADDR_POS_F, 0);
    STORE(ADDR_POS_F_ANT, 0);

    LOADN(0, 15);
    STORE(ADDR_LINHA_F, 0);

    LOADN(0, 20);
    STORE(ADDR_COLUNA_F, 0);

    LOADN(0, 1);
    STORE(ADDR_QTD_POLICIAIS, 0);

    LOADN(1, ADDR_POS_P);
    LOADN(0, 41);
    STOREI(1, 0);

    LOADN(1, ADDR_POS_P_ANT);
    STOREI(1, 0);

    LOADN(1, ADDR_LINHA_P);
    LOADN(0, 1);
    STOREI(1, 0);

    LOADN(1, ADDR_COLUNA_P);
    LOADN(0, 1);
    STOREI(1, 0);

    LOADN(0, 0);
    STORE(ADDR_CONTADOR_F, 0);
    STORE(ADDR_CONTADOR_LENTO_F, 0);
    STORE(ADDR_CONTADOR_PF, 0);
    STORE(ADDR_CONTADOR_LENTO_PF, 0);

    LOADN(0, 1200);
    STORE(ADDR_VELOCIDADE_PF, 0);

    LOADN(0, 0);
    STORE(ADDR_DINHEIRO_ATIVO, 0);
    LOADN(0, 0);
    STORE(ADDR_CONTADOR_SPAWN, 0);
    LOADN(0, 0);
    STORE(ADDR_MOEDA_DEZENA, 0);
    LOADN(0, 0);
    STORE(ADDR_MOEDA_UNIDADE, 0);

    LOADN(0, 73);
    STORE(ADDR_SEMENTE, 0);

    DesenhaInicial();
    DesenhaContadorMoedas();
    renderiza_ecra();

Jogo:
    if (halted || sairJogo) goto fim_programa;

    ControlaDinheiro();

    VerificaCapturaGeral();
    if (reiniciarJogo) goto main_entry;
    if (halted) goto fim_programa;

    LOAD(0, ADDR_CONTADOR_LENTO_F);
    INC(0);
    STORE(ADDR_CONTADOR_LENTO_F, 0);

    LOADN(1, 80);
    CMP(0, 1);
    if (flag_ne) goto VerificaPolicia;

    LOADN(0, 0);
    STORE(ADDR_CONTADOR_LENTO_F, 0);

    LeTeclado();
    if (sairJogo) goto fim_programa;

    VerificaCapturaGeral();
    if (reiniciarJogo) goto main_entry;
    if (halted) goto fim_programa;

VerificaPolicia:
    LOAD(0, ADDR_CONTADOR_LENTO_PF);
    INC(0);
    STORE(ADDR_CONTADOR_LENTO_PF, 0);

    LOAD(1, ADDR_VELOCIDADE_PF);
    CMP(0, 1);
    if (flag_le) goto ContinuaJogo;

    LOADN(0, 0);
    STORE(ADDR_CONTADOR_LENTO_PF, 0);

    MovimentoPF();
    VerificaCapturaGeral();
    if (reiniciarJogo) goto main_entry;
    if (halted) goto fim_programa;
    AtualizaPolicia();

ContinuaJogo:
    renderiza_ecra();
    usleep(1000);
    goto Jogo;

fim_programa:
    return 0;
}