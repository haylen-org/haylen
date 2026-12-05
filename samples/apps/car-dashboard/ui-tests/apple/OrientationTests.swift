import XCTest

#if os(iOS)
class OrientationTests: HaylenUITestCase {
    override func tearDownApp() throws {
        XCUIDevice.shared.orientation = .portrait
        try super.tearDownApp()
    }

    func testTheDashboardTurnsWithTheDevice() throws {
        waitFor(element("Navegação"))
        turnDevice(.landscapeLeft)
        waitFor(element("Aumentar temperatura do motorista"))
        try saveScreenshot("landscape")
        turnDevice(.portrait)
        waitFor(element("Aumentar temperatura do motorista"))
        try saveScreenshot("portrait")
    }

    func testTheDashboardControlsOpenWorkingViews() throws {
        turnDevice(.landscapeLeft)
        tap("Aproximar mapa")
        tap("Afastar mapa")
        tap("Alternar orientação do mapa")
        tap("Escolher destino")
        tap("Parque do Lago")
        waitFor(element("Navegação"))

        tap("Diminuir temperatura do motorista")
        tap("Aumentar temperatura do motorista")
        tap("Aquecimento do banco do passageiro")
        tap("Climatização automática do motorista")

        tap("Música")
        waitFor(element("Via Noturna"))
        tap("Reproduzir")
        waitFor(element("Pausar"))
        tap("Próxima")
        waitFor(element("Linha do Horizonte"))
        tap("Pausar")
        waitFor(element("Reproduzir"))
        tap("Fechar")

        tap("Telefone")
        tap("Ligar para Assistência")
        waitFor(element(startingWith: "Assistência · "))
        tap("Encerrar chamada")
        waitFor(element("Selecione um contato"))
        tap("Fechar")

        tap("Configurações")
        tap("Aumentar velocidade de cruzeiro")
        waitFor(element("Cruzeiro · 105 km/h"))
        tap("Pausar condução")
        tap("Fechar")
        try saveScreenshot("controls")

        tap("Apps")
        tap("Zerar Trip A")
        waitFor(element("Trip A · 0,0 km"))
        tap("Fechar")
    }
}
#endif
