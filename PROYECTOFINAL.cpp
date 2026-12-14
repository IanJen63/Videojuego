// ==================== LIBRERIAS ====================
#include <SFML/Graphics.hpp>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <queue>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

// ==================== PARTE LOGICA (no usa SFML) ====================
// --- Tipos basicos: mapa y posicion ---
using Mapa = std::vector<std::string>;
const int SALIDA = 10;

// Simbolos del mapa:
// # pared   . paso   % pared falsa   N nota   K llave
// Y enemigo horizontal   V enemigo vertical
// 1-9 puerta hacia ese nivel   X salida de la nave
struct Pos {
    int f, c;
    bool operator==(const Pos& o) const { return f == o.f && c == o.c; }
};

// --- Grafo: conexiones entre niveles ---
// Grafo de niveles con lista de adyacencia
class Grafo {
    std::map<int, std::set<int>> ady;
public:
    void conectar(int a, int b) { ady[a].insert(b); ady[b].insert(a); }
    bool conectados(int a, int b) const {
        auto it = ady.find(a);
        return it != ady.end() && it->second.count(b) > 0;
    }
};

// --- Enemigos: herencia y polimorfismo ---
// Clase base de los enemigos
class Enemigo {
protected:
    Pos pos;
    int dir = 1;
public:
    Enemigo(Pos p) : pos(p) {}
    virtual ~Enemigo() = default;  // destructor virtual
    Pos getPos() const { return pos; }
    virtual void patrullar(const Mapa& m) = 0;  // cada hijo la redefine
};

// Herencia: patrulla de izquierda a derecha
class EnemigoHorizontal : public Enemigo {
public:
    EnemigoHorizontal(Pos p) : Enemigo(p) {}
    void patrullar(const Mapa& m) override {
        if (m[pos.f][pos.c + dir] != '.') dir = -dir;
        if (m[pos.f][pos.c + dir] == '.') pos.c += dir;
    }
};

// Herencia: patrulla de arriba a abajo
class EnemigoVertical : public Enemigo {
public:
    EnemigoVertical(Pos p) : Enemigo(p) {}
    void patrullar(const Mapa& m) override {
        if (m[pos.f + dir][pos.c] != '.') dir = -dir;
        if (m[pos.f + dir][pos.c] == '.') pos.f += dir;
    }
};

// --- Jugador: posicion y llaves (tabla hash) ---
class Jugador {
private:
    Pos pos{1, 1};
    // Tabla hash con las llaves recogidas (se guarda el numero del nivel)
    std::unordered_set<int> llaves;
public:
    Jugador() = default;
    Pos getPos() const { return pos; }
    void setPos(Pos p) { pos = p; }
    void agregarLlave(int nivel) { llaves.insert(nivel); }
    bool tieneLlave(int nivel) const { return llaves.count(nivel) > 0; }
    std::size_t numLlaves() const { return llaves.size(); }
};

// --- Nivel: matriz del mapa y sus enemigos ---
class Nivel {
private:
    Mapa mapa;
    // Punteros de la clase base (polimorfismo)
    std::vector<std::shared_ptr<Enemigo>> enemigos;
public:
    Nivel() = default;
    Nivel(Mapa m) : mapa(m) {}

    const Mapa& getMapa() const { return mapa; }
    char celda(Pos p) const { return mapa[p.f][p.c]; }
    void vaciar(Pos p) { mapa[p.f][p.c] = '.'; }

    // Copia del nivel con los enemigos en su posicion inicial
    Nivel cargar() const {
        Nivel copia(mapa);
        for (int f = 0; f < 15; ++f)
            for (int c = 0; c < 15; ++c) {
                char x = mapa[f][c];
                if (x == 'Y')
                    copia.enemigos.push_back(std::make_shared<EnemigoHorizontal>(Pos{f, c}));
                else if (x == 'V')
                    copia.enemigos.push_back(std::make_shared<EnemigoVertical>(Pos{f, c}));
                else
                    continue;
                copia.mapa[f][c] = '.';
            }
        return copia;
    }

    bool hayEnemigoEn(Pos p) const {
        for (const auto& e : enemigos)
            if (e->getPos() == p) return true;
        return false;
    }

    // Mueve a los enemigos; regresa true si alguno se cruza con el jugador
    bool moverEnemigos(Pos antes, Pos ahora) {
        bool cruce = false;
        for (auto& e : enemigos) {
            Pos previa = e->getPos();
            e->patrullar(mapa);  // se ejecuta la version de cada hijo
            if (e->getPos() == antes && previa == ahora) cruce = true;
        }
        return cruce;
    }

    std::vector<Pos> posicionesEnemigos() const {
        std::vector<Pos> v;
        for (const auto& e : enemigos) v.push_back(e->getPos());
        return v;
    }
};

// --- Juego: reglas, puertas y movimiento ---
struct Candado {
    int llave;           // nivel donde esta la llave (0 = usa codigo)
    std::string codigo;
};

// Situacion actual de la partida; la parte grafica decide que pantalla dibujar
enum class Estado { Jugando, PideCodigo, Atrapado, Gano };

class Juego {
    std::map<int, Nivel> originales;
    // Tabla hash con las notas: numero de nivel -> texto de la pista
    std::unordered_map<int, std::string> notas;
    Nivel actual;
    Grafo grafo;
    Jugador jugador;
    std::set<int> desbloqueados{1};
    std::map<std::pair<int, int>, Candado> candados;
    int numNivel = 1;
    Pos inicio{1, 1};  // donde reapareces al reiniciar
    Estado estado = Estado::Jugando;
    std::string mensaje;
    int puertaPendiente = 0;  // puerta que espera el codigo
    int pasos = 0;  // puntaje: entre menos, mejor

    // Casilla junto a la puerta que lleva a "origen"
    Pos junto(int origen) const {
        for (int f = 0; f < 15; ++f)
            for (int c = 0; c < 15; ++c)
                if (actual.getMapa()[f][c] == '0' + origen)
                    return {f, c == 0 ? 1 : 13};
        return {1, 1};
    }

    void entrar(int destino, int origen) {
        numNivel = destino;
        actual = originales.at(destino).cargar();
        inicio = origen ? junto(origen) : Pos{1, 1};
        jugador.setPos(inicio);
        desbloqueados.insert(destino);
        mensaje.clear();
    }

    void reiniciar() {
        actual = originales.at(numNivel).cargar();
        jugador.setPos(inicio);
    }

    void cruzar(int destino) {
        ++pasos;  // cruzar puerta cuenta
        if (destino == SALIDA) estado = Estado::Gano;
        else entrar(destino, numNivel);
    }

    void usarPuerta(int destino) {
        if (destino == numNivel) {  // lazo del grafo
            reiniciar();
            mensaje = "Portal trampa! Vuelves al inicio.";
            return;
        }
        if (destino != SALIDA && desbloqueados.count(destino)) { cruzar(destino); return; }
        if (destino < numNivel) { mensaje = "Aun no desbloqueas ese nivel."; return; }
        if (!grafo.conectados(numNivel, destino)) return;

        auto it = candados.find({numNivel, destino});
        if (it != candados.end()) {
            const Candado& k = it->second;
            if (k.llave && !jugador.tieneLlave(k.llave)) {
                mensaje = "Cerrada. Necesitas la llave del nivel " + std::to_string(k.llave) + ".";
                return;
            }
            if (!k.llave) {
                puertaPendiente = destino;
                estado = Estado::PideCodigo;
                return;
            }
        }
        cruzar(destino);
    }

    void crearNiveles();

public:
    // ---- Consultas para la parte grafica ----
    Estado getEstado() const { return estado; }
    int getNivel() const { return numNivel; }
    int getPasos() const { return pasos; }
    std::size_t getLlaves() const { return jugador.numLlaves(); }
    const std::string& getMensaje() const { return mensaje; }
    const Mapa& getMapa() const { return actual.getMapa(); }
    Pos getPosJugador() const { return jugador.getPos(); }
    std::vector<Pos> getEnemigos() const { return actual.posicionesEnemigos(); }

    bool puertaAbierta(int destino) const {
        if (destino != SALIDA && desbloqueados.count(destino)) return true;
        if (destino < numNivel) return false;
        auto it = candados.find({numNivel, destino});
        if (it == candados.end()) return true;
        return it->second.llave && jugador.tieneLlave(it->second.llave);
    }

    // ---- Acciones ----
    void probarCodigo(const std::string& intento) {
        if (estado != Estado::PideCodigo) return;
        estado = Estado::Jugando;
        if (intento == candados.at({numNivel, puertaPendiente}).codigo) cruzar(puertaPendiente);
        else mensaje = "Codigo incorrecto.";
    }
    void cancelarCodigo() { estado = Estado::Jugando; }
    void continuar() { estado = Estado::Jugando; }  // despues de ser atrapado

    Juego() {
        crearNiveles();
        entrar(1, 0);
    }

    void mover(char tecla) {
        if (estado != Estado::Jugando) return;
        Pos n = jugador.getPos();
        if (tecla == 'w') --n.f;
        else if (tecla == 's') ++n.f;
        else if (tecla == 'a') --n.c;
        else if (tecla == 'd') ++n.c;
        else return;

        if (n.f < 0 || n.f >= 15 || n.c < 0 || n.c >= 15) return;
        char casilla = actual.celda(n);
        if (casilla == '#') return;

        if (casilla == 'X' || (casilla >= '1' && casilla <= '9')) {
            usarPuerta(casilla == 'X' ? SALIDA : casilla - '0');
            return;  // si no se abre, no gastas turno
        }

        mensaje.clear();
        Pos antes = jugador.getPos();
        jugador.setPos(n);
        ++pasos;
        bool choque = actual.hayEnemigoEn(n);

        if (casilla == 'N') mensaje = "NOTA: " + notas[numNivel];
        if (casilla == 'K') {
            jugador.agregarLlave(numNivel);
            originales[numNivel].vaciar(n);  // no reaparece
            actual.vaciar(n);
            mensaje = "Recogiste una llave.";
        }

        // Un paso del jugador = un paso de cada enemigo
        if (actual.moverEnemigos(antes, n)) choque = true;
        if (choque || actual.hayEnemigoEn(n)) {
            reiniciar();
            estado = Estado::Atrapado;
        }
    }
};

// --- Mapas, candados y notas ---
void Juego::crearNiveles() {
    const int aristas[][2] = {{1,2},{2,2},{2,3},{2,4},{1,8},{4,5},
                              {5,6},{6,7},{7,8},{8,9},{9,SALIDA}};
    for (auto& a : aristas) grafo.conectar(a[0], a[1]);

    candados[{2, 4}] = {3, ""};
    candados[{4, 5}] = {0, "314"};
    candados[{5, 6}] = {5, ""};
    candados[{7, 8}] = {0, "1308"};
    candados[{9, SALIDA}] = {9, ""};

    // Se llena la tabla hash de notas
    notas[1] = "No todas las paredes son reales... revisa lo mas profundo.";
    notas[3] = "Esta llave abre algo en la sala de los dos caminos.";
    notas[4] = "Los alienigenas adoran los primeros digitos de Pi (3 cifras).";
    notas[6] = "Mitad de un codigo: 13 _ _";
    notas[7] = "La otra mitad del codigo: _ _ 08";
    notas[8] = "La ultima puerta solo abre con la llave del nivel 9.";
    notas[9] = "Toma la llave y corre!";

    originales[1] = Nivel({
        "###############",
        "#.............#",
        "##.##########.#",
        "#.............#",
        "#######.#######",
        "#......N......#",
        "#.###########.#",
        "#.............#",
        "###.#######.###",
        "#.............2",
        "#######.#######",
        "#.............#",
        "##########%####",
        "#.............8",
        "###############"
    });

    originales[2] = Nivel({
        "###############",
        "1.............#",
        "##.##########.#",
        "#.............#",
        "#######.#######",
        "#.............3",
        "#.###########.#",
        "#......Y......#",
        "###.#######V###",
        "#.............2",
        "#######.#######",
        "#......Y......#",
        "##.##########.#",
        "#.............4",
        "###############"
    });

    originales[3] = Nivel({
        "###############",
        "2.............#",
        "##.##########.#",
        "#.............#",
        "#######.#######",
        "#......Y......#",
        "#.###########.#",
        "#......N......#",
        "###.#######.###",
        "#......Y......#",
        "#######.#######",
        "#.............#",
        "##.##########.#",
        "#............K#",
        "###############"
    });

    originales[4] = Nivel({
        "###############",
        "2.............#",
        "##.##########.#",
        "#.............#",
        "#######.#######",
        "#......N......#",
        "#.###########.#",
        "#......Y......#",
        "###V#######.###",
        "#.............#",
        "#######.#######",
        "#......Y......#",
        "##.##########.#",
        "#.............5",
        "###############"
    });

    originales[5] = Nivel({
        "###############",
        "4.............#",
        "##.##########.#",
        "#.............#",
        "#######.#######",
        "#......Y......#",
        "#.###########.#",
        "#............K#",
        "###.#######.###",
        "#......Y......#",
        "#######.#######",
        "#......Y......#",
        "##.##########.#",
        "#.............6",
        "###############"
    });

    originales[6] = Nivel({
        "###############",
        "5.............#",
        "##.##########.#",
        "#.............#",
        "#######.#######",
        "#.............#",
        "#.###########.#",
        "#......N......#",
        "###.#######.###",
        "#.............#",
        "#######.#######",
        "#.............#",
        "##.##########.#",
        "#.............7",
        "###############"
    });

    originales[7] = Nivel({
        "###############",
        "6.............#",
        "##.##########.#",
        "#......Y......#",
        "#######.#######",
        "#.............#",
        "#.###########.#",
        "#......N......#",
        "###.#######V###",
        "#......Y......#",
        "#######.#######",
        "#......Y......#",
        "##.##########.#",
        "#.............8",
        "###############"
    });

    originales[8] = Nivel({
        "###############",
        "1.............#",
        "##.##########.#",
        "#.............#",
        "#######.#######",
        "#......N......#",
        "#.###########.#",
        "7.............#",
        "###.#######.###",
        "#.............#",
        "#######.#######",
        "#.............#",
        "##.##########.#",
        "#.............9",
        "###############"
    });

    originales[9] = Nivel({
        "###############",
        "8.............#",
        "##.##########.#",
        "#......N......#",
        "#######.#######",
        "#......Y......#",
        "#.###########.#",
        "#............K#",
        "###.#######.###",
        "#......Y......#",
        "#######.#######",
        "#......Y......#",
        "##.##########.#",
        "#.............X",
        "###############"
    });
}

// --- Ranking: monticulo y archivo .dat ---
// Ranking de puntajes con un MONTICULO binario minimo,
// guardado en un archivo binario (.dat)
class Ranking {
private:
    // Registro de tamano fijo, sin punteros
    struct Registro {
        char nombre[20];
        int pasos;
    };
    using Puntaje = std::pair<int, std::string>;  // {pasos, nombre}
    // std::greater deja en la cima al de menos pasos
    std::priority_queue<Puntaje, std::vector<Puntaje>,
                        std::greater<Puntaje>> monticulo;
    const std::string archivo = "ranking.dat";

    void cargar() {
        std::ifstream in(archivo, std::ios::binary);
        if (!in.is_open()) return;  // primera vez: aun no existe
        Registro r;
        while (in.read(reinterpret_cast<char*>(&r), sizeof(r))) {
            r.nombre[19] = '\0';
            monticulo.push({r.pasos, r.nombre});
        }
        in.close();
    }

    void guardar(const Registro& r) const {
        std::ofstream out(archivo, std::ios::binary | std::ios::app);
        if (!out.is_open()) {
            std::cout << "No se pudo abrir " << archivo << '\n';
            return;
        }
        out.write(reinterpret_cast<const char*>(&r), sizeof(r));
        out.close();
        if (out.fail()) std::cout << "Error al guardar " << archivo << '\n';
    }

public:
    Ranking() { cargar(); }

    void agregar(const std::string& nombre, int pasos) {
        Registro r{};  // todo en ceros
        nombre.copy(r.nombre, sizeof(r.nombre) - 1);
        r.pasos = pasos;
        monticulo.push({pasos, r.nombre});
        guardar(r);
    }

    std::vector<Puntaje> mejores(std::size_t n) const {
        auto copia = monticulo;  // copia para no vaciar el original
        std::vector<Puntaje> v;
        while (!copia.empty() && v.size() < n) {
            v.push_back(copia.top());
            copia.pop();
        }
        return v;
    }
};

// ==================== PARTE GRAFICA (SFML 3): dibuja y lee el teclado ====================
class Grafica {
private:
    enum class Pantalla { Inicio, Juego, Nombre, Ranking };
    static constexpr float T = 48.f;  // tamano de cada casilla

    sf::RenderWindow ventana;
    sf::Font fuente;
    std::map<std::string, sf::Texture> texturas;
    std::unique_ptr<Juego> juego;
    Ranking ranking;
    Pantalla pantalla = Pantalla::Inicio;
    std::string escrito;  // codigo o nombre que se esta tecleando
    sf::Clock reloj;      // evita que la tecla anterior se cuele en el texto

    void imagen(const std::string& nombre, float x, float y, float w, float h) {
        sf::Sprite s(texturas.at(nombre));
        sf::Vector2u t = texturas.at(nombre).getSize();
        s.setScale({w / t.x, h / t.y});
        s.setPosition({x, y});
        ventana.draw(s);
    }

    void texto(const std::string& cadena, float x, float y, unsigned tam,
               sf::Color color = sf::Color::White) {
        sf::Text t(fuente, cadena, tam);
        t.setFillColor(color);
        t.setOutlineColor(sf::Color::Black);
        t.setOutlineThickness(2.f);
        t.setPosition({x, y});
        ventana.draw(t);
    }

    void cuadro(float x, float y, float w, float h) {
        sf::RectangleShape r({w, h});
        r.setPosition({x, y});
        r.setFillColor(sf::Color(0, 0, 0, 190));
        ventana.draw(r);
    }

    // Parte un mensaje largo en varios renglones
    static std::string ajustar(const std::string& s, std::size_t ancho) {
        std::string salida, linea, palabra;
        for (char c : s + " ") {
            if (c != ' ') { palabra += c; continue; }
            if (!linea.empty() && linea.size() + palabra.size() >= ancho) {
                salida += linea + "\n";
                linea.clear();
            }
            linea += (linea.empty() ? "" : " ") + palabra;
            palabra.clear();
        }
        return salida + linea;
    }

    void dibujarTablero() {
        int nivel = juego->getNivel();
        imagen("Nivel" + std::to_string(nivel), 0, 0, 960, 720);
        const Mapa& m = juego->getMapa();
        for (int f = 0; f < 15; ++f)
            for (int c = 0; c < 15; ++c) {
                char x = m[f][c];
                float px = c * T, py = f * T;
                if (x == '#' || x == '%') {  // la pared falsa se ve igual
                    imagen("Pared", px, py, T, T);
                    continue;
                }
                imagen("Camino", px, py, T, T);
                if (x == 'K') imagen("Llave", px, py, T, T);
                else if (x == 'N') imagen("Notas", px, py, T, T);
                else if (x == 'X' || (x >= '1' && x <= '9')) {
                    int d = x == 'X' ? SALIDA : x - '0';
                    if (d == nivel) imagen("PortalTrampa", px, py, T, T);
                    else imagen(juego->puertaAbierta(d) ? "PuertaAbierta" : "PuertaCerrada",
                                px, py, T, T);
                    // Etiqueta S/E (la puerta secreta no se anuncia)
                    if (!(nivel == 1 && d == 8))
                        texto(d == SALIDA ? "FIN" : (d >= nivel ? "S" : "E") + std::to_string(d),
                              px + 6, py + 12, 18);
                }
            }
        for (const Pos& e : juego->getEnemigos())
            imagen("Enemigo", e.c * T, e.f * T, T, T);
        Pos p = juego->getPosJugador();
        imagen("Protagonista", p.c * T + 8, p.f * T, T - 16, T);

        cuadro(720, 0, 240, 720);
        texto("NIVEL " + std::to_string(nivel), 735, 30, 34);
        texto("Pasos: " + std::to_string(juego->getPasos()), 735, 100, 22);
        texto("Llaves: " + std::to_string(juego->getLlaves()), 735, 135, 22);
        texto(ajustar(juego->getMensaje(), 18), 735, 220, 18, sf::Color::Yellow);
        texto("W A S D: mover\nEsc: menu", 735, 640, 18);
    }

    void dibujar() {
        ventana.clear();
        if (pantalla == Pantalla::Inicio) {
            imagen("PantallaDeInicio", 0, 0, 960, 720);
            texto("ESCAPE DE LA NAVE", 180, 80, 52);
            texto("Enter: jugar    R: ranking    Esc: salir", 200, 620, 24);
        } else if (pantalla == Pantalla::Ranking) {
            imagen("rankeds", 0, 0, 960, 720);
            cuadro(230, 60, 500, 600);
            texto("RANKING", 390, 90, 44);
            int lugar = 1;
            float y = 180;
            for (const auto& p : ranking.mejores(10)) {
                texto(std::to_string(lugar++) + ". " + p.second, 260, y, 24);
                texto(std::to_string(p.first) + " pasos", 560, y, 24);
                y += 40;
            }
            texto("Enter: menu", 400, 615, 22);
        } else if (pantalla == Pantalla::Nombre) {
            imagen("Salida", 0, 0, 960, 720);
            texto("LOGRASTE ESCAPAR!", 200, 90, 48);
            cuadro(230, 480, 500, 150);
            texto("Tu nombre: " + escrito + "_", 260, 505, 28);
            texto("Enter: guardar", 260, 575, 20);
        } else {
            dibujarTablero();
            if (juego->getEstado() == Estado::Atrapado) {
                imagen("Perder", 0, 0, 960, 720);
                texto("TE ATRAPARON!", 270, 80, 52, sf::Color::Red);
                texto("Enter: reintentar el nivel", 300, 630, 26);
            } else if (juego->getEstado() == Estado::PideCodigo) {
                cuadro(160, 280, 400, 160);
                texto("Codigo: " + escrito + "_", 190, 305, 32);
                texto("Enter: probar   Esc: cancelar", 190, 390, 18);
            }
        }
        ventana.display();
    }

    void cambiarA(Pantalla p) {
        pantalla = p;
        escrito.clear();
        reloj.restart();
    }

    void teclaPresionada(sf::Keyboard::Key k) {
        using Key = sf::Keyboard::Key;
        bool enter = k == Key::Enter, esc = k == Key::Escape;

        if (pantalla == Pantalla::Inicio) {
            if (enter) {
                juego = std::make_unique<Juego>();  // partida nueva
                cambiarA(Pantalla::Juego);
            } else if (k == Key::R) cambiarA(Pantalla::Ranking);
            else if (esc) ventana.close();
        } else if (pantalla == Pantalla::Ranking) {
            if (enter || esc) cambiarA(Pantalla::Inicio);
        } else if (pantalla == Pantalla::Nombre) {
            if (k == Key::Backspace && !escrito.empty()) escrito.pop_back();
            else if (enter && !escrito.empty()) {
                ranking.agregar(escrito, juego->getPasos());
                cambiarA(Pantalla::Ranking);
            }
        } else if (juego->getEstado() == Estado::Atrapado) {
            if (enter) juego->continuar();
        } else if (juego->getEstado() == Estado::PideCodigo) {
            if (k == Key::Backspace && !escrito.empty()) escrito.pop_back();
            else if (esc) juego->cancelarCodigo();
            else if (enter) juego->probarCodigo(escrito);
        } else {
            if (esc) cambiarA(Pantalla::Inicio);
            else if (k == Key::W || k == Key::Up) juego->mover('w');
            else if (k == Key::S || k == Key::Down) juego->mover('s');
            else if (k == Key::A || k == Key::Left) juego->mover('a');
            else if (k == Key::D || k == Key::Right) juego->mover('d');
            if (juego->getEstado() == Estado::PideCodigo) {
                escrito.clear();
                reloj.restart();
            }
        }
        if (pantalla == Pantalla::Juego && juego->getEstado() == Estado::Gano)
            cambiarA(Pantalla::Nombre);
    }

    void textoEscrito(char32_t u) {
        if (reloj.getElapsedTime().asMilliseconds() < 150) return;
        if (u <= 32 || u > 126 || escrito.size() >= 15) return;
        bool codigo = pantalla == Pantalla::Juego &&
                      juego->getEstado() == Estado::PideCodigo;
        if (codigo || pantalla == Pantalla::Nombre) escrito += static_cast<char>(u);
    }

public:
    bool cargarRecursos() {
        namespace fs = std::filesystem;
        std::vector<std::string> archivos = {
            "Camino.png", "Enemigo.png", "Llave.png", "Notas.png", "PantallaDeInicio.png",
            "Pared.png", "Perder.jpg", "PortalTrampa.png", "Protagonista.png",
            "PuertaAbierta.png", "PuertaCerrada.png", "rankeds.jpg", "Salida.jpg"};
        for (int i = 1; i <= 9; ++i) archivos.push_back("Nivel" + std::to_string(i) + ".jpg");

        bool bien = true;
        for (const std::string& a : archivos) {
            std::string clave = a.substr(0, a.find('.'));
            if (!texturas[clave].loadFromFile("assets/" + a)) {
                std::cout << "Falta assets/" << a << '\n';
                bien = false;
            }
            texturas[clave].setSmooth(true);
        }
        // Usa el primer .ttf que encuentre en assets
        bool hayFuente = false;
        if (fs::is_directory("assets"))
            for (const auto& e : fs::directory_iterator("assets"))
                if (!hayFuente && e.path().extension() == ".ttf")
                    hayFuente = fuente.openFromFile(e.path());
        if (!hayFuente) std::cout << "Falta un archivo .ttf en assets\n";
        return bien && hayFuente;
    }

    void ejecutar() {
        ventana.create(sf::VideoMode({960u, 720u}), "Escape de la nave");
        // Si la pantalla es chica, la ventana se reduce
        if (sf::VideoMode::getDesktopMode().size.y < 800) ventana.setSize({800u, 600u});
        ventana.setFramerateLimit(60);
        ventana.setKeyRepeatEnabled(false);

        while (ventana.isOpen()) {
            while (const std::optional evento = ventana.pollEvent()) {
                if (evento->is<sf::Event::Closed>()) ventana.close();
                else if (const auto* k = evento->getIf<sf::Event::KeyPressed>())
                    teclaPresionada(k->code);
                else if (const auto* t = evento->getIf<sf::Event::TextEntered>())
                    textoEscrito(t->unicode);
            }
            if (ventana.isOpen()) dibujar();
        }
    }
};

// ==================== MAIN ====================
int main() {
    Grafica grafica;
    if (!grafica.cargarRecursos()) return 1;
    grafica.ejecutar();
}