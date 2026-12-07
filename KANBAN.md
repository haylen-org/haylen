# Project Kanban

<!-- KANBAN:BOARD:START -->

| TODO (350 tasks) | DOING (32 tasks) | BLOCKED (2 tasks) | REVIEW (0 tasks) | TESTING (27 tasks) | DONE (102 tasks, 30 days) |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **[KB-376 · Um contrato de host só: as plataformas da engine usam o `port::Host` e o `port::Player`, como um port](#kb-376)**<br>🔴 critical · `refactor` · 9/10 | **[KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)**<br>🔴 critical · `epic` · 10/10 | **[KB-341 · Achar a causa da parada de 90 s do quadro na abertura de um app no simulador do iOS](#kb-341)**<br>🟠 high · `bug` · 5/10 | — | **[KB-022 · Concluir os itens abertos do grupo BA e conferir contra o código a engine sem APIs de sistema, o ciclo de…](#kb-022)**<br>🟠 high · `feature` · 3/10 | **[KB-448 · O aviso de saída usa o tema do app que abriu o projeto](#kb-448)**<br>🟠 high · `feature` · 4/10 |
| **[KB-378 · O `core::Engine` vira um núcleo, e cada subsistema vira um plugin que dá o seu serviço](#kb-378)**<br>🔴 critical · `refactor` · 10/10 | **[KB-365 · Contrato de plugins v2: serviços por interface, estágios com nome e o app que troca ou tira um plugin embutido](#kb-365)**<br>🔴 critical · `refactor` · 9/10 | **[KB-144 · Componentes de nós 3D](#kb-144)**<br>🟡 medium · `feature` · 5/10 | — | **[KB-029 · Gravar o áudio do app](#kb-029)**<br>🟠 high · `feature` · 3/10 | **[KB-447 · Carregar módulos WebAssembly compactados em hospedagem estática](#kb-447)**<br>🟠 high · `fix` · 5/10 |
| **[KB-477 · Bloco 1 da GUI: base no renderizador 2D e a fonte padrão fora do Dear ImGui](#kb-477)**<br>🔴 critical · `feature` · 6/10 | **[KB-431 · A GUI retida tem desenho, input e foco próprios, sem o Dear ImGui](#kb-431)**<br>🔴 critical · `improvement` · 10/10 | — | — | **[KB-030 · Seleção de objetos na tela e gizmos no inspetor de desenvolvimento](#kb-030)**<br>🟠 high · `feature` · 3/10 | **[KB-445 · Reconstruir o Smart Home com a composição do painel de referência](#kb-445)**<br>🟠 high · `feature` · 8/10 |
| **[KB-478 · Bloco 2 da GUI: identidade dos nós com estado guardado e invalidação](#kb-478)**<br>🔴 critical · `refactor` · 7/10 | **[KB-357 · Uma arquitetura de nós só para o 2D e o 3D, com um núcleo comum e componentes abertos](#kb-357)**<br>🟠 high · `refactor` · 9/10 | — | — | **[KB-311 · Os relatórios de crash mostram a função, o arquivo e a linha dentro da engine em toda plataforma](#kb-311)**<br>🟠 high · `fix` · 6/10 | **[KB-443 · Refinar o Smart Home como painel de parede](#kb-443)**<br>🟠 high · `fix` · 7/10 |
| **[KB-479 · Bloco 3 da GUI: propriedades e eventos tipados dos componentes](#kb-479)**<br>🔴 critical · `refactor` · 8/10 | **[KB-360 · O repositório diz só o que existe, sem sobras, e as regras que já valem ganham guarda](#kb-360)**<br>🟠 high · `task` · 4/10 | — | — | **[KB-328 · Ritmo de quadros de baixa latência em todo dispositivo de GPU](#kb-328)**<br>🟠 high · `feature` · 7/10 | **[KB-441 · Refinar a leitura e integrar as telas ao painel de carro](#kb-441)**<br>🟠 high · `fix` · 6/10 |
| **[KB-480 · Bloco 4 da GUI: o motor de layout por restrições](#kb-480)**<br>🔴 critical · `refactor` · 9/10 | **[KB-363 · Um registro de tipos em C++ e eventos tipados num barramento só](#kb-363)**<br>🟠 high · `refactor` · 8/10 | — | — | **[KB-340 · Máquinas de lote prontas para cada plataforma: Windows, Linux com GPU e Android](#kb-340)**<br>🟠 high · `improvement` · 5/10 | **[KB-440 · Refazer o painel de carro interativo conforme a referência](#kb-440)**<br>🟠 high · `feature` · 7/10 |
| **[KB-481 · Bloco 5 da GUI: o programa de caixas do renderizador 2D](#kb-481)**<br>🔴 critical · `feature` · 8/10 | **[KB-395 · A UI com um runtime próprio da engine, com superfícies, propriedades tipadas e acessibilidade por provedores, e o ImGui só como camada de ferramentas](#kb-395)**<br>🟠 high · `refactor` · 10/10 | — | — | **[KB-349 · Os testes de UI do iOS na CI dizem por que o simulador parou, em vez de falhar ao desligá-lo](#kb-349)**<br>🟠 high · `bug` · 3/10 | **[KB-420 · O teclado do Android começa uma vez só em cada campo que recebe o foco](#kb-420)**<br>🟠 high · `bug` · 4/10 |
| **[KB-482 · Bloco 6 da GUI: listas de desenho com o pintor e o replay](#kb-482)**<br>🔴 critical · `refactor` · 8/10 | **[KB-449 · O dedo que sai do círculo do joystick virtual passa a mover a câmera junto](#kb-449)**<br>🟠 high · `bug` · 5/10 | — | — | **[KB-355 · Nenhum objeto compilado guarda um caminho absoluto da árvore, para o cache do compilador valer entre pastas](#kb-355)**<br>🟠 high · `bug` · 4/10 | **[KB-413 · Uma árvore de build guarda o toolchain que a configurou e configura de novo quando ele muda, como já faz com o compilador](#kb-413)**<br>🟠 high · `bug` · 3/10 |
| **[KB-483 · Bloco 7 da GUI: o modelo de estilo com partes e blocos de estado e de condição](#kb-483)**<br>🔴 critical · `feature` · 9/10 | **[KB-450 · Voltar a um app de paisagem em retrato derruba o app com o erro do viewport da câmera](#kb-450)**<br>🟠 high · `bug` · 5/10 | — | — | **[KB-410 · O CI guarda as fontes de cada dependência pelo seu próprio pin, e uma falha de download do GitHub não derruba um job](#kb-410)**<br>🟠 high · `improvement` · 4/10 | **[KB-411 · O template de app C++ compila no conjunto pequeno do CI, que roda em todo push](#kb-411)**<br>🟠 high · `test` · 3/10 |
| **[KB-484 · Bloco 8 da GUI: tokens e temas com as preferências de acessibilidade no estilo](#kb-484)**<br>🔴 critical · `feature` · 7/10 | **[KB-451 · Copiar o relatório da tela de erro na web responde "Copy refused"](#kb-451)**<br>🟠 high · `bug` · 5/10 | — | — | **[KB-412 · O teste do trace grava o span do job sem depender do tempo dos workers](#kb-412)**<br>🟠 high · `bug` · 2/10 | **[KB-409 · O `JobSystem` não aloca nada depois de aquecido, mesmo numa máquina carregada](#kb-409)**<br>🟠 high · `bug` · 4/10 |
| **[KB-485 · Bloco 9 da GUI: transições com molas e a animação do layout](#kb-485)**<br>🔴 critical · `feature` · 8/10 | **[KB-453 · A página web não deixa o navegador dar zoom, selecionar texto nem roubar gestos do app](#kb-453)**<br>🟠 high · `bug` · 4/10 | — | — | **[KB-414 · O app do iPad abre só nas orientações do `haylen.json`](#kb-414)**<br>🟠 high · `bug` · 3/10 | **[KB-407 · A verificação de Release da Apple, do Android e da web confere que o app entregue não nomeia pasta da máquina](#kb-407)**<br>🟡 medium · `feature` · 6/10 |
| **[KB-486 · Bloco 10 da GUI: efeitos de grupo com filtros e máscaras](#kb-486)**<br>🔴 critical · `feature` · 8/10 | **[KB-457 · Completar a publicação do Runner no iOS, no tvOS e no Android com screenshots de marketing](#kb-457)**<br>🟠 high · `task` · 6/10 | — | — | **[KB-415 · As bibliotecas nativas compilam para o visionOS e o Mac Catalyst, e os testes NAT passam no Apple Vision Pro](#kb-415)**<br>🟠 high · `bug` · 4/10 | **[KB-405 · O dispositivo WebGPU não se perde no Chrome do Linux com o SwiftShader](#kb-405)**<br>🟠 high · `bug` · 5/10 |
| **[KB-487 · Bloco 11 da GUI: camadas e o roteador de input](#kb-487)**<br>🔴 critical · `refactor` · 7/10 | **[KB-076 · Núcleo do graphics3d::Renderer em engine/src/3d/graphics/](#kb-076)**<br>🟡 medium · `feature` · 8/10 | — | — | **[KB-419 · Os ajudantes da física 3D vivem até o `destroy` ou o fim do mundo, mesmo sem a referência do Lua](#kb-419)**<br>🟠 high · `bug` · 5/10 | **[KB-369 · Toda entrada vinda de outra linguagem passa por um só guarda de erros](#kb-369)**<br>🟠 high · `bug` · 5/10 |
| **[KB-489 · Bloco 13 da GUI: lista de exibição com hit test e a arena de gestos](#kb-489)**<br>🔴 critical · `refactor` · 9/10 | **[KB-078 · Câmeras graphics3d::Camera](#kb-078)**<br>🟡 medium · `feature` · 8/10 | — | — | **[KB-422 · Todo teste de 3D mostra a cena em 3D pelo renderizador 3D](#kb-422)**<br>🟠 high · `improvement` · 7/10 | **[KB-364 · Um `core::Lifetime` para tudo que registra, e tarefas com dependências no job system](#kb-364)**<br>🟠 high · `refactor` · 7/10 |
| **[KB-490 · Bloco 14 da GUI: a rolagem com a sensação de cada plataforma e as canetas](#kb-490)**<br>🔴 critical · `improvement` · 7/10 | **[KB-080 · Malhas](#kb-080)**<br>🟡 medium · `feature` · 5/10 | — | — | **[KB-423 · A leitura do cache do bucket R2 no CI não estoura o tempo](#kb-423)**<br>🟠 high · `bug` · 4/10 | **[KB-362 · O JavaScript da web em classes, sem nome escrito pelos dois lados, e um splash só](#kb-362)**<br>🟠 high · `refactor` · 7/10 |
| **[KB-491 · Bloco 15 da GUI: o foco sobre alvos retidos](#kb-491)**<br>🔴 critical · `refactor` · 7/10 | **[KB-091 · Antisserrilhado](#kb-091)**<br>🟡 medium · `feature` · 5/10 | — | — | **[KB-424 · Um quadro que repete o anterior não inicia uma thread do pool de tarefas](#kb-424)**<br>🟠 high · `bug` · 4/10 | **[KB-361 · A árvore de docs tem um bloco de referência dos manifestos e da linha de comando, e cada assunto numa página só](#kb-361)**<br>🟠 high · `task` · 5/10 |
| **[KB-492 · Bloco 16 da GUI: overlays e o posicionamento dos popups](#kb-492)**<br>🔴 critical · `refactor` · 6/10 | **[KB-107 · O núcleo do glTF 2.0 inteiro, sem nada para depois](#kb-107)**<br>🟡 medium · `feature` · 8/10 | — | — | **[KB-425 · O teclado do Android volta depois que o aparelho gira com um campo editando](#kb-425)**<br>🟠 high · `bug` · 4/10 | **[KB-359 · Todo Python do repositório segue as regras do código, com o Ruff e o `ArchitectureTest`](#kb-359)**<br>🟡 medium · `refactor` · 5/10 |
| **[KB-493 · Bloco 17 da GUI: apresentações e mensagens nas camadas da GUI própria](#kb-493)**<br>🔴 critical · `refactor` · 7/10 | **[KB-123 · Modelo de material graphics3d::Material](#kb-123)**<br>🟡 medium · `feature` · 7/10 | — | — | **[KB-051 · Tipos de textura até graphics](#kb-051)**<br>🟡 medium · `feature` · 5/10 | **[KB-356 · A leitura de um render target que o contexto do OpenGL não entrega falha com a frase certa também no primeiro uso da GPU](#kb-356)**<br>🟡 medium · `bug` · 3/10 |
| **[KB-494 · Bloco 18 da GUI: campos de texto sobre o documento com preenchimento automático e edição por toque](#kb-494)**<br>🔴 critical · `improvement` · 9/10 | **[KB-124 · Material PBR padrão completo](#kb-124)**<br>🟡 medium · `feature` · 8/10 | — | — | **[KB-093 · Pipeline HDR e cor](#kb-093)**<br>🟡 medium · `feature` · 7/10 | **[KB-350 · A leitura de um render target de volume segue o mesmo contrato em todo dispositivo de GPU](#kb-350)**<br>🟡 medium · `bug` · 3/10 |
| **[KB-495 · Bloco 19 da GUI: acessibilidade a partir da lista de exibição](#kb-495)**<br>🔴 critical · `refactor` · 7/10 | **[KB-134 · Luzes em haylen::lighting3d (engine/src/3d/lighting/, Lua haylen.lighting3d, componente de nó)](#kb-134)**<br>🟡 medium · `feature` · 7/10 | — | — | **[KB-095 · Bloom, brilho e luz](#kb-095)**<br>🟡 medium · `feature` · 5/10 | **[KB-178 · Ganchos de passo e ajudantes em C++](#kb-178)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-498 · Bloco 22 da GUI: as janelas de depuração na GUI própria](#kb-498)**<br>🔴 critical · `refactor` · 6/10 | **[KB-135 · Culling de luzes](#kb-135)**<br>🟡 medium · `feature` · 5/10 | — | — | **[KB-096 · Efeitos de espaço de tela](#kb-096)**<br>🟡 medium · `feature` · 5/10 | **[KB-177 · Eventos de contato](#kb-177)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-499 · Bloco 23 da GUI: a remoção do Dear ImGui](#kb-499)**<br>🔴 critical · `refactor` · 6/10 | **[KB-136 · Sombras](#kb-136)**<br>🟡 medium · `feature` · 7/10 | — | — | **[KB-163 · Ragdoll e animação física](#kb-163)**<br>🟡 medium · `feature` · 3/10 | **[KB-176 · Consultas](#kb-176)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-006 · Fechamento da plataforma em SDL3 e da RHI](#kb-006)**<br>🟠 high · `epic` · 9/10 | **[KB-156 · Clipes e trilhas em haylen::animation3d (engine/src/3d/animation/, Lua haylen.animation3d)](#kb-156)**<br>🟡 medium · `feature` · 7/10 | — | — | **[KB-175 · Corpos moles](#kb-175)**<br>🟡 medium · `feature` · 3/10 | **[KB-173 · Personagem](#kb-173)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-010 · Estabilização do texto, da ferramenta, dos samples e revisão geral](#kb-010)**<br>🟠 high · `epic` · 9/10 | **[KB-157 · Esqueletos e skin](#kb-157)**<br>🟡 medium · `feature` · 7/10 | — | — | **[KB-186 · Navegação no espaço para agentes que voam e nadam](#kb-186)**<br>🟡 medium · `feature` · 3/10 | **[KB-404 · Parar as máquinas de nuvem em execução](#kb-404)**<br>🟡 medium · `task` · 2/10 |
| **[KB-011 · Limpeza de legibilidade em todos os arquivos da engine](#kb-011)**<br>🟠 high · `feature` · 3/10 | **[KB-158 · Alvos de morph](#kb-158)**<br>🟡 medium · `feature` · 3/10 | — | — | **[KB-188 · Sentidos da IA](#kb-188)**<br>🟡 medium · `feature` · 7/10 | **[KB-354 · O pacote pronto do OpenSSL que o Varn importa é achado pelo `find_package` no Windows](#kb-354)**<br>🟠 high · `bug` · 3/10 |
| **[KB-012 · O AGENTS.md com tudo o que for relevante do que este grupo muda no projeto](#kb-012)**<br>🟠 high · `feature` · 3/10 | **[KB-170 · Formas](#kb-170)**<br>🟡 medium · `feature` · 5/10 | — | — | **[KB-345 · Os builds de Linux linkam com o lld, que usa muito menos memória que o ld do GNU](#kb-345)**<br>🟡 medium · `improvement` · 4/10 | **[KB-352 · A navegação 3D tem uma corrida entre threads ao assar a navmesh em segundo plano](#kb-352)**<br>🟠 high · `bug` · 3/10 |
| **[KB-020 · Revisar este grupo inteiro no fim, item por item, conferindo que cada pedido está feito, testado e documentado](#kb-020)**<br>🟠 high · `task` · 3/10 | **[KB-174 · Veículos](#kb-174)**<br>🟡 medium · `feature` · 3/10 | — | — | **[KB-347 · As informações de debug guardam caminhos relativos, como os nomes de arquivo das macros](#kb-347)**<br>🟡 medium · `improvement` · 5/10 | **[KB-143 · Árvore de nós 3D em haylen::nodes3d (engine/src/3d/nodes/, Lua haylen.nodes3d)](#kb-143)**<br>🟡 medium · `feature` · 7/10 |
| **[KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)**<br>🟠 high · `epic` · 9/10 | **[KB-199 · Água](#kb-199)**<br>🟡 medium · `feature` · 5/10 | — | — | — | **[KB-055 · Render targets completos em graphics::RenderTarget (hoje só cor)](#kb-055)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-069 · Variantes de shader sem explosão](#kb-069)**<br>🟠 high · `feature` · 5/10 | **[KB-452 · Desenhar de novo o ícone de girar a tela com um SVG bem feito](#kb-452)**<br>🟡 medium · `improvement` · 3/10 | — | — | — | **[KB-344 · Os testes não deixam pastas temporárias para trás e não engolem o erro de apagá-las](#kb-344)**<br>🟡 medium · `bug` · 3/10 |
| **[KB-348 · Todo tipo de uma dimensão leva 2D ou 3D no nome, no C++ e no Lua](#kb-348)**<br>🟠 high · `refactor` · 8/10 | **[KB-455 · Abrir projetos no Runner por links haylen-runner://open/url e open/path](#kb-455)**<br>🟡 medium · `feature` · 5/10 | — | — | — | **[KB-343 · Os testes parametrizados têm nomes estáveis no CTest](#kb-343)**<br>🟡 medium · `bug` · 2/10 |
| **[KB-366 · A camada Lua organizada em `toolkit/`, `runtime/`, `development/` e `debug/`, com um `lua::Module` por módulo e o `haylen.bridge`](#kb-366)**<br>🟠 high · `refactor` · 7/10 | **[KB-456 · Botão para copiar a URL do zip de cada exemplo do playground do site](#kb-456)**<br>🟡 medium · `feature` · 2/10 | — | — | — | **[KB-342 · Dois testes do Lua falham quando a máquina está carregada](#kb-342)**<br>🟠 high · `bug` · 4/10 |
| **[KB-367 · Os contextos do 2D em camadas, sem ciclos, como os do 3D](#kb-367)**<br>🟠 high · `refactor` · 7/10 | **[KB-454 · O comando haylen serve toma a pasta atual quando não recebe pasta](#kb-454)**<br>🟢 low · `improvement` · 2/10 | — | — | — | **[KB-335 · O teste do corpo grande pelo TLS do Varn falha às vezes no Windows arm64](#kb-335)**<br>🟠 high · `bug` · 4/10 |
| **[KB-372 · Os dispositivos de GPU dividem as regras do contrato e as peças que não dependem da API](#kb-372)**<br>🟠 high · `refactor` · 8/10 | — | — | — | — | **[KB-334 · O `haylen app verify` de um produto da Apple acha o projeto do último build](#kb-334)**<br>🟠 high · `bug` · 2/10 |
| **[KB-373 · Uma tabela de nomes por enum, `core::EnumTable`, com o `EnumNames` ao lado de cada enum no núcleo](#kb-373)**<br>🟠 high · `refactor` · 6/10 | — | — | — | — | **[KB-333 · No Android, o campo levantado não cai e sobe de novo quando o aparelho gira com o teclado aberto](#kb-333)**<br>🟡 medium · `bug` · 4/10 |
| **[KB-374 · A física 2D com o vocabulário, o modelo de formas e os pontos de extensão da física 3D, e o `Character2D`](#kb-374)**<br>🟠 high · `refactor` · 9/10 | — | — | — | — | **[KB-332 · O teste de UI do tvOS espera o teclado do sistema aceitar teclas antes de digitar](#kb-332)**<br>🟡 medium · `bug` · 3/10 |
| **[KB-375 · Nada silenciado, nenhuma mensagem fora do padrão e o clang-tidy ligado, em todo canal e em toda linguagem](#kb-375)**<br>🟠 high · `refactor` · 8/10 | — | — | — | — | **[KB-331 · A verificação de cada commit pega os avisos que só o GCC e o MSVC dão](#kb-331)**<br>🟡 medium · `improvement` · 5/10 |
| **[KB-379 · Uma pilha de rede só, no laço do Varn, com uma API pública em C++, e o Poco sai](#kb-379)**<br>🟠 high · `refactor` · 7/10 | — | — | — | — | **[KB-330 · No Android, o teclado fecha às vezes quando o aparelho gira com um campo editando](#kb-330)**<br>🟠 high · `bug` · 4/10 |
| **[KB-380 · A engine recebe a janela e os serviços da plataforma separados, por capacidade, e toda plataforma relata pela API de port](#kb-380)**<br>🟠 high · `refactor` · 9/10 | — | — | — | — | **[KB-329 · No Mac Catalyst e no iPad, cliques e teclas vêm do UIKit, de qualquer origem](#kb-329)**<br>🟠 high · `bug` · 5/10 |
| **[KB-383 · Um `input::InputSystem` com dispositivos registrados por caminho de controle, uma ordem de entrada e ações completas](#kb-383)**<br>🟠 high · `refactor` · 9/10 | — | — | — | — | **[KB-327 · As mensagens da camada SDL não repetem o texto de erro do SDL](#kb-327)**<br>🟡 medium · `bug` · 3/10 |
| **[KB-384 · O áudio com um dono só, decodificadores registrados e um `audio::Spatializer` com o ouvinte 3D](#kb-384)**<br>🟠 high · `refactor` · 7/10 | — | — | — | — | **[KB-326 · Um app que redesenha só quando algo muda continua enviando pelo WebSocket enquanto há bytes à espera](#kb-326)**<br>🟡 medium · `bug` · 2/10 |
| **[KB-385 · Assets tipados, registrados pelo plugin dono do tipo, e todo arquivo do pacote como um asset](#kb-385)**<br>🟠 high · `refactor` · 8/10 | — | — | — | — | **[KB-324 · Corrigir os defeitos confirmados da revisão da RHI no Vulkan](#kb-324)**<br>🟠 high · `fix` · 6/10 |
| **[KB-386 · Toda chamada que devolve uma promise termina em `Async`, com o cancelamento nas opções, uma forma de erro e um tempo só para as esperas](#kb-386)**<br>🟠 high · `refactor` · 6/10 | — | — | — | — | **[KB-323 · Corrigir os defeitos confirmados da revisão da RHI no OpenGL e WebGPU](#kb-323)**<br>🟠 high · `fix` · 6/10 |
| **[KB-387 · A camada SDL só com o SDL, a janela da página web numa classe e um desktop Wayland nativo no Linux](#kb-387)**<br>🟠 high · `refactor` · 8/10 | — | — | — | — | **[KB-322 · Corrigir os defeitos confirmados da revisão da RHI no Direct3D](#kb-322)**<br>🟠 high · `fix` · 6/10 |
| **[KB-388 · O headless é um port de verdade, com serviços de teste, e o lançamento de apps tem uma pilha só](#kb-388)**<br>🟠 high · `refactor` · 6/10 | — | — | — | — | **[KB-321 · Corrigir os defeitos confirmados da revisão da RHI no SDL](#kb-321)**<br>🟠 high · `fix` · 6/10 |
| **[KB-389 · Uma só linguagem de animação: esqueleto e pose, clipe, animador, e a máquina de estados sem dimensão](#kb-389)**<br>🟠 high · `refactor` · 8/10 | — | — | — | — | **[KB-320 · Conferir no Wayland duas telas iguais pelo nome da saída](#kb-320)**<br>🟡 medium · `test` · 2/10 |
| **[KB-391 · Uma cena é dona de um `nodes::World`, com as árvores e os subsistemas do seu mundo](#kb-391)**<br>🟠 high · `refactor` · 7/10 | — | — | — | — | **[KB-318 · A mensagem de aviso do áudio não repete o texto de erro da biblioteca de áudio](#kb-318)**<br>🟡 medium · `fix` · 2/10 |
| **[KB-393 · O vocabulário da API Lua: handles, um verbo para criar e um para acabar, um jeito de ouvir, `save` e `restore`](#kb-393)**<br>🟠 high · `refactor` · 9/10 | — | — | — | — | **[KB-317 · O Vulkan devolve a memória de GPU que sobra depois de uma rajada de cargas](#kb-317)**<br>🟡 medium · `performance` · 4/10 |
| **[KB-394 · Cada capacidade de cada plataforma é uma instância com o seu estado, com as mesmas palavras em toda plataforma](#kb-394)**<br>🟠 high · `refactor` · 9/10 | — | — | — | — | **[KB-316 · No Wayland, a linha de quadros não trava quando a tela apaga ou a janela some](#kb-316)**<br>🟠 high · `bug` · 5/10 |
| **[KB-397 · Tudo numa classe e num namespace em toda linguagem, com a regra de cada linguagem e o seu teste](#kb-397)**<br>🟠 high · `refactor` · 7/10 | — | — | — | — | **[KB-315 · O player gera o mesmo identificador quando roda direto uma pasta sem identificador](#kb-315)**<br>🟡 medium · `fix` · 2/10 |
| **[KB-399 · As pastas, os alvos e os namespaces da plataforma: um namespace por pasta, o runtime numa pasta própria e cada variante ao lado do seu cabeçalho](#kb-399)**<br>🟠 high · `refactor` · 8/10 | — | — | — | — | **[KB-314 · O projeto do app tem controle total sobre o projeto nativo de cada plataforma](#kb-314)**<br>🟠 high · `task` · 6/10 |
| **[KB-400 · Cada tipo tem um nome único na engine, igual em C++ e em Lua, com a dimensão, e o teste que o guarda](#kb-400)**<br>🟠 high · `refactor` · 9/10 | — | — | — | — | **[KB-313 · O app escolhe os aparelhos do iOS em que roda: iPhone, iPad ou os dois](#kb-313)**<br>🟠 high · `feature` · 4/10 |
| **[KB-401 · O projeto de testes com as categorias por dimensão, uma categoria para cada módulo 3D e as regras das amostras guardadas](#kb-401)**<br>🟠 high · `test` · 7/10 | — | — | — | — | **[KB-312 · O haylen test compila o runtime da plataforma desta máquina](#kb-312)**<br>🟠 high · `fix` · 3/10 |
| **[KB-402 · A API Lua completa: os pontos de extensão do C++ em Lua, a prova da exportação e a referência conferida na hora de rodar](#kb-402)**<br>🟠 high · `test` · 7/10 | — | — | — | — | **[KB-230 · Jolt Physics como dependência em engine/cmake/haylen-dependencies.cmake](#kb-230)**<br>🟡 medium · `feature` · 7/10 |
| **[KB-403 · O `AGENTS.md` descreve a organização final, e toda regra que um programa enxerga tem o seu teste](#kb-403)**<br>🟠 high · `task` · 5/10 | — | — | — | — | **[KB-190 · Estruturas espaciais em haylen::spatial3d (engine/src/3d/spatial/, Lua haylen.spatial3d)](#kb-190)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-417 · Texto e caminhos que mudam a cada quadro reaproveitam a memória do quadro anterior](#kb-417)**<br>🟠 high · `improvement` · 6/10 | — | — | — | — | **[KB-185 · Consultas e agentes](#kb-185)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-429 · O primeiro desenho 3D não lê o pacote de shaders inteiro na thread do quadro](#kb-429)**<br>🟠 high · `bug` · 6/10 | — | — | — | — | **[KB-184 · Obstáculos e ligações](#kb-184)**<br>🟡 medium · `feature` · 3/10 |
| **[KB-430 · O OpenGL ES do SwiftShader antigo não registra nenhum erro nos quadros do renderizador 3D](#kb-430)**<br>🟠 high · `bug` · 3/10 | — | — | — | — | **[KB-183 · Malha de navegação 3D em haylen::navigation3d pela Recast e Detour](#kb-183)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-432 · Componentes de edição de texto e de código na GUI do motor](#kb-432)**<br>🟠 high · `feature` · 8/10 | — | — | — | — | **[KB-172 · Restrições](#kb-172)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-435 · A GUI aguenta o uso de um editor no celular e no desktop](#kb-435)**<br>🟠 high · `bug` · 5/10 | — | — | — | — | **[KB-171 · Camadas de colisão](#kb-171)**<br>🟡 medium · `feature` · 3/10 |
| **[KB-437 · Componentes de ferramentas e vistas de mídia na GUI](#kb-437)**<br>🟠 high · `feature` · 8/10 | — | — | — | — | **[KB-169 · Corpos physics3d::Body](#kb-169)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-442 · A parte cinza da ferramenta do G3D-005 não pisca no modo com o mundo](#kb-442)**<br>🟠 high · `bug` · 3/10 | — | — | — | — | **[KB-168 · Mundo physics3d::World (engine/src/3d/physics/)](#kb-168)**<br>🟡 medium · `feature` · 7/10 |
| **[KB-444 · A luz da iluminação global de tela do G3D-013 fica parada numa cena parada](#kb-444)**<br>🟠 high · `bug` · 4/10 | — | — | — | — | **[KB-114 · Imagens WebP](#kb-114)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-458 · Refazer os testes de 3D do projeto de testes como demos interativas que mostram cada recurso](#kb-458)**<br>🟠 high · `epic` · 9/10 | — | — | — | — | **[KB-106 · Leitor de glTF 2.0 em haylen::gltf (engine/src/3d/gltf/)](#kb-106)**<br>🟡 medium · `feature` · 7/10 |
| **[KB-459 · Controles nativos dentro da GUI do motor, com layout, recorte, ordem e input](#kb-459)**<br>🟠 high · `feature` · 9/10 | — | — | — | — | **[KB-053 · Samplers completos](#kb-053)**<br>🟡 medium · `feature` · 3/10 |
| **[KB-460 · Revisar todos os testes e tirar os inúteis, repetidos e que não testam nada de verdade](#kb-460)**<br>🟠 high · `chore` · 7/10 | — | — | — | — | **[KB-052 · Formatos de pixel novos com tabelas de capacidade por API (filtrável, renderizável, mesclável e de storage)](#kb-052)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-462 · Efeitos 3D de tela e de lente escritos num shader, a partir do Lua](#kb-462)**<br>🟠 high · `feature` · 6/10 | — | — | — | — | **[KB-045 · Usos de buffer separados do modo de atualização em gpu::Device (engine/include/haylen/gpu/Device.hpp)](#kb-045)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-463 · Áudio procedural a partir do Lua](#kb-463)**<br>🟠 high · `feature` · 4/10 | — | — | — | — | **[KB-032 · Convenções 3D fixas em toda a engine](#kb-032)**<br>🟡 medium · `feature` · 8/10 |
| **[KB-465 · Desenho próprio e acessibilidade do que o app desenha, numa GUI, a partir do Lua](#kb-465)**<br>🟠 high · `feature` · 6/10 | — | — | — | — | **[KB-013 · Conferir a entrada de texto no Windows (numa VM da Azure) e no Mac Catalyst por testes automáticos](#kb-013)**<br>🟠 high · `task` · 3/10 |
| **[KB-488 · Bloco 12 da GUI: o modelo de documento de texto e o `haylen.text`](#kb-488)**<br>🟠 high · `feature` · 8/10 | — | — | — | — | **[KB-003 · Conferir o Tiny Island no macOS, no Mac Catalyst e no player de desktop](#kb-003)**<br>🟢 low · `test` · 5/10 |
| **[KB-496 · Bloco 20 da GUI: painéis divididos e o contrato de layout](#kb-496)**<br>🟠 high · `feature` · 5/10 | — | — | — | — | **[KB-325 · O teste dos bytes que esperam para sair do WebSocket falha às vezes no macOS](#kb-325)**<br>🟠 high · `bug` · 3/10 |
| **[KB-497 · Bloco 21 da GUI: arrastar e soltar](#kb-497)**<br>🟠 high · `feature` · 6/10 | — | — | — | — | **[KB-310 · O haylen.json só exige o que a engine e a plataforma realmente precisam](#kb-310)**<br>🟠 high · `fix` · 3/10 |
| **[KB-500 · Bloco 24 da GUI: quadros de plugins na GPU sem cópia](#kb-500)**<br>🟠 high · `feature` · 8/10 | — | — | — | — | **[KB-309 · Os shards do sanitizer de endereços perdem a máquina da CI](#kb-309)**<br>🟠 high · `bug` · 4/10 |
| **[KB-501 · Bloco 25 da GUI: o nó das vistas nativas com o serviço da plataforma e o compositor](#kb-501)**<br>🟠 high · `feature` · 8/10 | — | — | — | — | **[KB-308 · Conferir na web um app com window.resizable falso](#kb-308)**<br>🟡 medium · `task` · 2/10 |
| **[KB-502 · Bloco 26 da GUI: vistas nativas nas plataformas da Apple](#kb-502)**<br>🟠 high · `feature` · 8/10 | — | — | — | — | **[KB-307 · Na web, o canvas do modo de página não acompanha a mudança de densidade da tela](#kb-307)**<br>🟡 medium · `bug` · 3/10 |
| **[KB-503 · Bloco 27 da GUI: vistas nativas no Android](#kb-503)**<br>🟠 high · `feature` · 9/10 | — | — | — | — | **[KB-306 · Um toque ou clique instantâneo num campo às vezes não começa a edição na web](#kb-306)**<br>🟠 high · `bug` · 5/10 |
| **[KB-504 · Bloco 28 da GUI: vistas nativas na web](#kb-504)**<br>🟠 high · `feature` · 8/10 | — | — | — | — | **[KB-305 · No navegador de desktop com tela de alta densidade, o canvas fica preso no tamanho da janela do haylen.json](#kb-305)**<br>🟠 high · `bug` · 4/10 |
| **[KB-505 · Bloco 29 da GUI: vistas nativas no Windows e no Linux e todas as plataformas juntas](#kb-505)**<br>🟠 high · `feature` · 7/10 | — | — | — | — | **[KB-302 · A descoberta dos testes do Linux deixa um arquivo na pasta `engine/tests`](#kb-302)**<br>🟡 medium · `bug` · 2/10 |
| **[KB-506 · Bloco 30 da GUI: GUIs em superfícies de saídas e de render targets](#kb-506)**<br>🟠 high · `feature` · 6/10 | — | — | — | — | **[KB-301 · A tela de erro expõe os seus elementos aos leitores de tela no Windows](#kb-301)**<br>🟡 medium · `bug` · 3/10 |
| **[KB-507 · Bloco 31 da GUI: o editor de texto](#kb-507)**<br>🟠 high · `feature` · 7/10 | — | — | — | — | **[KB-300 · A tecla segurada no Windows repete no ritmo do sistema](#kb-300)**<br>🟡 medium · `bug` · 4/10 |
| **[KB-508 · Bloco 32 da GUI: a vista do editor de código](#kb-508)**<br>🟠 high · `feature` · 7/10 | — | — | — | — | **[KB-299 · O foco pedido por uma GUI não tira o foco que a pessoa já deu](#kb-299)**<br>🟠 high · `bug` · 4/10 |
| **[KB-509 · Bloco 33 da GUI: os serviços de linguagem do editor de código](#kb-509)**<br>🟠 high · `feature` · 6/10 | — | — | — | — | **[KB-298 · A página web aborta depois que o runtime termina, e o executor dos testes de GPU esconde](#kb-298)**<br>🟠 high · `bug` · 4/10 |
| **[KB-510 · Bloco 34 da GUI: o editor de texto rico](#kb-510)**<br>🟠 high · `feature` · 6/10 | — | — | — | — | **[KB-294 · O teclado do Android não mostra sugestões num campo de texto do app](#kb-294)**<br>🟠 high · `bug` · 3/10 |
| **[KB-511 · Bloco 35 da GUI: o inspetor e a paleta de comandos](#kb-511)**<br>🟠 high · `feature` · 6/10 | — | — | — | — | **[KB-293 · Modo do mouse da janela: normal, oculto, travado, preso e preso oculto](#kb-293)**<br>🟠 high · `feature` · 5/10 |
| **[KB-512 · Bloco 36 da GUI: a grade de dados completa com a tabela em árvore e a linha do tempo](#kb-512)**<br>🟠 high · `feature` · 7/10 | — | — | — | — | **[KB-027 · Vários gamepads ao mesmo tempo sem perder nada em toda plataforma](#kb-027)**<br>🟠 high · `feature` · 5/10 |
| **[KB-513 · Bloco 37 da GUI: gráficos e seletores de data e hora](#kb-513)**<br>🟠 high · `feature` · 5/10 | — | — | — | — | **[KB-018 · Medir as texturas de hoje nos aparelhos modestos, como a base de comparação do item de KTX2 e Basis Universal…](#kb-018)**<br>🟠 high · `feature` · 3/10 |
| **[KB-514 · Bloco 38 da GUI: vistas de mídia](#kb-514)**<br>🟠 high · `feature` · 7/10 | — | — | — | — | **[KB-009 · Revisar de novo, item por item, a camada de plataforma em SDL3, a RHI, os dispositivos de GPU e os testes em…](#kb-009)**<br>🟠 high · `task` · 3/10 |
| **[KB-516 · Bloco 40 da GUI: componentes em Lua e as medidas finais](#kb-516)**<br>🟠 high · `feature` · 6/10 | — | — | — | — | **[KB-008 · Enviar só a região alterada de uma textura dinâmica](#kb-008)**<br>🟠 high · `feature` · 5/10 |
| **[KB-031 · Suporte 3D e XR](#kb-031)**<br>🟡 medium · `epic` · 9/10 | — | — | — | — | **[KB-007 · Rodar os recursos de janela, texto e plataforma do Windows e do Linux numa máquina real, alugada na AWS ou na…](#kb-007)**<br>🟠 high · `feature` · 3/10 |
| **[KB-033 · Mundos grandes](#kb-033)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | **[KB-303 · Login simulado pelo httpbin no app de fotos, no lugar do plugin sign-in do Tiny Island](#kb-303)**<br>🟠 high · `refactor` · 3/10 |
| **[KB-035 · Plugins internos do 3D em engine/src/plugins/ pelo mesmo contrato plugins::Plugin que o 2D usa](#kb-035)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | **[KB-272 · Os builds da CI falham com qualquer aviso nos alvos da engine, para que as correções de avisos tenham um…](#kb-272)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-036 · Ordem do quadro com 3D, escrita em docs/core/architecture.md](#kb-036)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | **[KB-044 · Estado térmico e de desempenho do sistema em platform::System e haylen.system…](#kb-044)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-037 · Handles e threads de todo objeto 3D](#kb-037)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | **[KB-034 · Matemática em lote e SIMD](#kb-034)**<br>🟡 medium · `feature` · 5/10 |
| **[KB-038 · Dados em lote entre Lua e C++ sem chamada por objeto](#kb-038)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | **[KB-028 · Nada silenciado](#kb-028)**<br>🟠 high · `refactor` · 5/10 |
| **[KB-039 · A API Lua do 3D como uma API só, com as palavras do 2D e de docs/tools/api-policy.md](#kb-039)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | **[KB-026 · No Apple TV, o analógico de um gamepad não sobe nos menus (só o direcional sobe)](#kb-026)**<br>🟠 high · `bug` · 3/10 |
| **[KB-040 · Níveis de qualidade e capacidades do renderizador 3D](#kb-040)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | **[KB-025 · O mouse às vezes para por alguns segundos e a janela deixa de receber eventos enquanto um jogo roda: achar a…](#kb-025)**<br>🟠 high · `bug` · 5/10 |
| **[KB-041 · Seções novas do haylen.json, validadas pelo esquema com erros claros e lidas antes de qualquer Lua](#kb-041)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | **[KB-024 · Tirar os ganchos de teste da API pública do DebugPlugin](#kb-024)**<br>🟠 high · `refactor` · 5/10 |
| **[KB-042 · Mouse relativo para câmeras em primeira pessoa e de voo, sobre o window.setMouseMode('locked') e o input.mouseDelta()…](#kb-042)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | **[KB-023 · Os testes instrumentados das bibliotecas Android rodam pelo haylen test --target android no emulador e num…](#kb-023)**<br>🟠 high · `feature` · 5/10 |
| **[KB-043 · Acessibilidade no 3D](#kb-043)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | **[KB-019 · Teste de regressão do cartão de destaque do music-streaming numa janela de iPad mini em retrato, conferindo…](#kb-019)**<br>🟠 high · `test` · 3/10 |
| **[KB-046 · Compute no gpu::Device](#kb-046)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | **[KB-017 · Testes pytest das referências de plugins por repositório git (git, ref e path) e do haylen.lock](#kb-017)**<br>🟠 high · `test` · 5/10 |
| **[KB-047 · Simulação por texturas no nível portátil](#kb-047)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | **[KB-016 · O check da web confere o carregamento](#kb-016)**<br>🟠 high · `feature` · 5/10 |
| **[KB-048 · Algoritmos de GPU prontos em graphics::GpuAlgorithms, por compute no nível moderno](#kb-048)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | **[KB-015 · Testes de UI de PLG-023 em samples/tests/ui-tests/apple e samples/tests/ui-tests/android, que conferem que os…](#kb-015)**<br>🟠 high · `test` · 3/10 |
| **[KB-049 · Barreiras e hazards](#kb-049)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | **[KB-014 · Escrever TextInputTests.kt em samples/tests/ui-tests/android, como o TextInputTests.swift da Apple](#kb-014)**<br>🟠 high · `feature` · 3/10 |
| **[KB-050 · Draws indiretos](#kb-050)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-054 · Renderização em várias camadas num pass (multiview)](#kb-054)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-056 · Consultas de GPU](#kb-056)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-057 · Formatos de vértice e topologias para 3D](#kb-057)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-058 · Texturas externas para XR](#kb-058)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-059 · Cache de pipelines](#kb-059)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-060 · Envio e memória de GPU para 3D](#kb-060)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-061 · Grafo de render em graphics::RenderGraph (engine/include/haylen/graphics/RenderGraph.hpp, comum a 2D, 3D e XR)](#kb-061)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-062 · O renderizador 2D monta seus passes no grafo de render](#kb-062)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-063 · Composição de 2D, 3D, UI, saídas e XR no mesmo quadro](#kb-063)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-064 · Marcadores de depuração de GPU por pass e grupo em todas as APIs, com os nomes dos passes do grafo, para que…](#kb-064)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-065 · A tabela de capacidades por API e plataforma em docs/graphics/rhi.md cobre cada recurso novo e o estado de…](#kb-065)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-066 · Estágio de compute no haylen-shaderc](#kb-066)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-067 · Buffers e imagens de storage no compilador](#kb-067)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-068 · Reflexão 3D no compilador](#kb-068)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-070 · Formato do pacote .shader com programas de compute, recursos de storage, variantes, recursos exigidos e…](#kb-070)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-071 · Bibliotecas Metal pré-compiladas também para os programas do renderizador 3D, para que o dispositivo Metal…](#kb-071)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-072 · Biblioteca de shaders 3D em engine/shaders/include/haylen/3d/](#kb-072)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-073 · Contrato de superfície para shaders 3D de apps e plugins](#kb-073)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-074 · Grafos de material no compilador](#kb-074)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-075 · Recarga de shaders e materiais 3D no desenvolvimento](#kb-075)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-077 · Planos de recorte e cortes de seção](#kb-077)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-079 · Controles de câmera prontos em graphics3d, com mouse, toque, teclado, gamepad e controle remoto de TV](#kb-079)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-081 · Primitivas e geradores de geometria](#kb-081)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-082 · Utilitários de malha em graphics3d::MeshTools, que trabalham sobre MeshData em jobs sem Lua, com versão…](#kb-082)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-083 · Linhas e pontos 3D](#kb-083)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-084 · Instanciação e lotes](#kb-084)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-085 · Caminhos de render avançados, medidos antes de entrar](#kb-085)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-086 · Traçado de caminhos progressivo no nível moderno](#kb-086)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-087 · Culling](#kb-087)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-088 · Níveis de detalhe](#kb-088)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-089 · Transparência](#kb-089)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-090 · Várias visões e alvos](#kb-090)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-092 · Escala de resolução](#kb-092)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-094 · Saída HDR em telas HDR onde a plataforma oferece, com o pico de brilho da tela lido pela API do sistema, o…](#kb-094)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-097 · Efeitos de câmera](#kb-097)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-098 · Efeitos estilizados de pós](#kb-098)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-099 · Pós por visão em Lua e C++](#kb-099)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-100 · Visões de depuração e estatísticas do 3D](#kb-100)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-101 · Desenho de depuração 3D](#kb-101)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-102 · Billboards, sprites e texto no mundo](#kb-102)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-103 · GUIs no mundo](#kb-103)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-104 · Rótulos e marcadores presos ao mundo](#kb-104)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-105 · Picking](#kb-105)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-108 · Extensões de material e de textura do glTF, todas as ratificadas no registro do Khronos e na mesma fase do…](#kb-108)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-109 · Extensões de geometria, cena e comportamento do glTF, todas as ratificadas no registro do Khronos e na mesma…](#kb-109)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-110 · Conformidade com o glTF 2.0, a prova do suporte de 100%](#kb-110)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-111 · Asset de modelo](#kb-111)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-112 · KTX2 e Basis Universal](#kb-112)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-113 · Imagens HDR e EXR](#kb-113)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-115 · Perfis de compressão de texturas](#kb-115)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-116 · Preparação de modelos glTF no build](#kb-116)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-117 · Importação de modelos pela ferramenta de importação, o haylen-model com o comando haylen app import](#kb-117)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-118 · Exportadores](#kb-118)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-119 · Streaming de conteúdo 3D](#kb-119)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-120 · Inspeção de glTF em Lua (haylen.gltf)](#kb-120)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-121 · Recarga e dependências de assets 3D](#kb-121)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-122 · Segurança de todos os parsers 3D](#kb-122)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-125 · Outros modelos de luz embutidos, escolhidos por model no material](#kb-125)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-126 · Materiais com shaders próprios pelo contrato de superfície](#kb-126)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-127 · Coleções de parâmetros de cena e de visão](#kb-127)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-128 · Grafos de material na engine](#kb-128)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-129 · Decalques](#kb-129)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-130 · Efeitos por stencil nos materiais](#kb-130)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-131 · Materiais e efeitos de material prontos, feitos pelo contrato de superfície e pelos grafos em…](#kb-131)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-132 · Arame e coordenadas baricêntricas](#kb-132)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-133 · Texturas vivas em materiais 3D](#kb-133)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-137 · Ambiente e IBL em lighting3d::Environment, por mundo ou por câmera](#kb-137)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-138 · Sondas de reflexo](#kb-138)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-139 · Iluminação global difusa](#kb-139)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-140 · Neblina](#kb-140)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-141 · Céu e atmosfera](#kb-141)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-142 · Qualidade e orçamentos de luz e sombra](#kb-142)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-145 · Comportamentos em Lua presos a nós](#kb-145)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-146 · Cenas e prefabs 3D](#kb-146)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-147 · Integração com as cenas de hoje (core::Scene)](#kb-147)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-148 · Streaming de mundo](#kb-148)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-149 · Interação com o mundo 3D](#kb-149)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-150 · Grafos de comportamento do glTF (KHR_interactivity), lidos em haylen::gltf e executados em nodes3d](#kb-150)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-151 · Gizmos de transformação em tempo de execução e o gizmo de eixos no canto da visão, que mostra a orientação da…](#kb-151)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-152 · Grade de ladrilhos 3D](#kb-152)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-153 · Inspetor 3D no desenvolvimento](#kb-153)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-154 · Caminhos, marcadores e anexos](#kb-154)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-155 · Interpolação de desenho no passo fixo](#kb-155)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-159 · Animador com camadas](#kb-159)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-160 · Árvores de mistura e máquinas de estado](#kb-160)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-161 · Redirecionamento de animações](#kb-161)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-162 · IK e animação procedural como modificadores de esqueleto em pilha depois da animação](#kb-162)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-164 · Linha do tempo de cinema](#kb-164)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-165 · Opções de animação na preparação de modelos](#kb-165)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-166 · Texturas de animação de vértices](#kb-166)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-167 · Física 3D pela Jolt Physics, como dependência fixada no CMake da engine, com o mesmo cuidado da física 2D](#kb-167)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-179 · Ligação entre física e nós 3D](#kb-179)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-180 · Gravar e restaurar o estado do mundo para rollback em rede, repetição e testes, com o hash de estado](#kb-180)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-181 · Fratura 3D](#kb-181)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-182 · Guia docs/3d/physics.md com os problemas comuns da física 3D e a solução de cada um, e um teste do projeto de…](#kb-182)**<br>🟡 medium · `docs` · 5/10 | — | — | — | — | — |
| **[KB-187 · Grafos de caminhos genéricos em 3D para apps que montam suas próprias redes, como as faixas do trânsito de…](#kb-187)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-189 · Desenho de depuração da navegação pelos desenhos 3D, e o guia docs/3d/navigation.md](#kb-189)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-191 · Posição 3D no mixer (audio::Mixer)](#kb-191)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-192 · Áudio binaural (HRTF) para fones e XR,](#kb-192)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-193 · Oclusão e ambiente acústico](#kb-193)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-194 · Ciclo de vida do áudio 3D](#kb-194)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-195 · Análise do áudio](#kb-195)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-196 · Partículas 3D na CPU em haylen::particles3d (engine/src/3d/particles/, Lua haylen.particles3d)](#kb-196)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-197 · Partículas na GPU no nível moderno](#kb-197)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-198 · Rastros e fitas 3D](#kb-198)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-200 · Terreno em haylen::terrain3d (engine/src/3d/terrain/, Lua haylen.terrain3d)](#kb-200)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-201 · Vegetação e vento](#kb-201)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-202 · Geração procedural 3D em haylen::procedural3d (engine/src/3d/procedural/, Lua haylen.procedural3d)](#kb-202)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-203 · Splats gaussianos](#kb-203)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-204 · Nuvens de pontos e volumes](#kb-204)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-205 · Núcleo de XR em haylen::xr (engine/include/haylen/xr/, engine/src/xr/, Lua haylen.xr)](#kb-205)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-206 · Renderização de XR](#kb-206)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-207 · Entrada de XR](#kb-207)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-208 · Runtime OpenXR](#kb-208)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-209 · Runtime do visionOS pelos Compositor Services](#kb-209)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-210 · Runtime WebXR](#kb-210)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-211 · AR de celular por plugin](#kb-211)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-212 · Recursos de XR protegidos por permissão pelo ponto de extensão xr::Extension, que plugins implementam para…](#kb-212)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-213 · Conforto e interface em XR como ajudantes de haylen.xr](#kb-213)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-214 · Runtime de XR de desenvolvimento](#kb-214)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-215 · Janelas e painéis do sistema](#kb-215)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-216 · Empacotamento de XR nos backends](#kb-216)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-217 · Protocolo de checagem de XR em docs/tools/hardware-testing.md](#kb-217)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-218 · Pontos de extensão do 3D, pela regra dos plugins sem limite do grupo BI](#kb-218)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-219 · Plugins de engine dentro de plugins nativos](#kb-219)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-220 · Extensões em C++ por subsistema, cada uma com exemplo e teste](#kb-220)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-221 · Plugins em Lua que melhoram a engine (plugins com implementations igual a lua e source/)](#kb-221)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-222 · Dados para editores](#kb-222)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-223 · Os mesmos mecanismos no 2D](#kb-223)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-224 · Modelo de plugin com extensões](#kb-224)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-225 · Campo de distância 2D da cena](#kb-225)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-226 · Partículas 2D na GPU no nível moderno, com a simulação de hoje na CPU como caminho do portátil e o estado…](#kb-226)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-227 · Malhas justas a partir do alfa dos sprites](#kb-227)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-228 · Camadas com máscaras de ossos nas animações de esqueleto 2D, no mesmo modelo do animador 3D. Testes](#kb-228)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-229 · Modelos 3D dentro de jogos 2D](#kb-229)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-231 · As outras dependências do 3D, cada uma fixada com SHA-256 na última release, com avisos desligados, sem cópia…](#kb-231)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-232 · Interação com o Varn](#kb-232)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-233 · Ferramenta de host haylen-model em engine/tools/model/, no SDK de desktop ao lado do haylen-content e listada…](#kb-233)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-234 · O build dos apps com 3D](#kb-234)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-235 · Esquemas](#kb-235)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-236 · Backends com 3D e XR](#kb-236)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-237 · O manifesto do SDK registra por fatia os runtimes de XR que ela traz e o esquema sdk.schema.json os descreve…](#kb-237)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-238 · CI sem jobs novos e sem repetir provas, pelas regras do AGENTS.md](#kb-238)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-239 · Testes de regras do repositório](#kb-239)**<br>🟡 medium · `test` · 3/10 | — | — | — | — | — |
| **[KB-240 · Testes em GPUs e aparelhos reais pelo docs/tools/hardware-testing.md](#kb-240)**<br>🟡 medium · `test` · 5/10 | — | — | — | — | — |
| **[KB-241 · Categorias novas do projeto de testes em samples/tests/source/categories/, cada uma com manifest.lua, um…](#kb-241)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-242 · Um jogo 3D completo em samples/games/ com nome e arte próprios no estilo da família da Tiny Island levado ao…](#kb-242)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-243 · Um jogo 3D de mundo aberto numa cidade em samples/games/, com nome e arte próprios no estilo da família da…](#kb-243)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-244 · Um app 3D de produto real com dados falsos em samples/apps/](#kb-244)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-245 · Amostras de estresse 3D em samples/stress/, cada uma com leitura na tela do tempo de quadro e das contagens](#kb-245)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-246 · Uma amostra de XR em samples/xr/ (categoria nova)](#kb-246)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-247 · Uma amostra C++ 3D em samples/cpp/ que usa a API C++ do 3D e registra um plugin de engine com um passe de…](#kb-247)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-248 · Arte 3D das amostras feita para o projeto, com as ferramentas de geração de modelos em tools/ que escrevem…](#kb-248)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-249 · Todo recurso 3D funciona em todas as plataformas e APIs gráficas da Haylen, ou a doc diz onde não e por quê…](#kb-249)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-250 · Organização dos testes do 3D](#kb-250)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-251 · Testes de conformidade de GPU para cada recurso novo da RHI no haylen-gpu-tests, em todas as APIs](#kb-251)**<br>🟡 medium · `test` · 7/10 | — | — | — | — | — |
| **[KB-252 · Imagens de referência do 3D](#kb-252)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-253 · Quadro sem alocação no 3D](#kb-253)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-254 · Testes Lua de cada módulo 3D](#kb-254)**<br>🟡 medium · `test` · 3/10 | — | — | — | — | — |
| **[KB-255 · Benchmarks do 3D no haylen engine bench, com suítes novas e as métricas P50, P95 e P99 de CPU e GPU, tempo de…](#kb-255)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-256 · Checagens de plataforma do 3D em cada plataforma que o item toca](#kb-256)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-257 · Auditoria final do 3D, depois de todas as fases](#kb-257)**<br>🟡 medium · `task` · 5/10 | — | — | — | — | — |
| **[KB-258 · Bloco docs/3d/ com índice e guias, um arquivo por assunto com os nomes que o mapa das seções usa](#kb-258)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-259 · Bloco docs/xr/ com índice e guias](#kb-259)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-260 · Páginas de referência novas em docs/lua-api/](#kb-260)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-261 · Guias atualizados na mesma mudança de cada item](#kb-261)**<br>🟡 medium · `docs` · 5/10 | — | — | — | — | — |
| **[KB-262 · Guia docs/core/extending.md de como crescer a engine em 2D e em 3D por plugins nativos e por plugins em Lua…](#kb-262)**<br>🟡 medium · `docs` · 3/10 | — | — | — | — | — |
| **[KB-263 · O AGENTS.md descreve o 3D e o XR no presente](#kb-263)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-264 · Revisar o projeto inteiro de novo em busca de bugs, código legado, código sem uso, erros, condições de…](#kb-264)**<br>🟡 medium · `task` · 3/10 | — | — | — | — | — |
| **[KB-266 · Acordar na hora certa no modo onChange do window.redraw](#kb-266)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-267 · Revisão de desempenho da engine inteira, medida nos aparelhos modestos, na web e nos desktops: shaders de…](#kb-267)**<br>🟡 medium · `task` · 8/10 | — | — | — | — | — |
| **[KB-268 · O AGENTS.md com tudo o que for relevante do projeto que mudar neste grupo](#kb-268)**<br>🟡 medium · `feature` · 3/10 | — | — | — | — | — |
| **[KB-269 · Revisar este grupo inteiro no fim, item por item, conferindo que cada pedido está feito, testado e documentado](#kb-269)**<br>🟡 medium · `task` · 3/10 | — | — | — | — | — |
| **[KB-270 · Engine isolada do sistema e C++ separado da camada Lua](#kb-270)**<br>🟡 medium · `epic` · 9/10 | — | — | — | — | — |
| **[KB-271 · Os samples de cada plugin do repositório irmão de plugins testam tudo o que a engine deixa aos plugins, de…](#kb-271)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-273 · Revisar este grupo inteiro no fim, item por item, conferindo que cada pedido está feito, testado e…](#kb-273)**<br>🟡 medium · `task` · 3/10 | — | — | — | — | — |
| **[KB-274 · Itens de BD que mudam com a camada Lua, a conferir quando cada um for feito](#kb-274)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-275 · Desfoque progressivo, polígonos com morph, layouts e rolagem aninhada](#kb-275)**<br>🟡 medium · `epic` · 9/10 | — | — | — | — | — |
| **[KB-276 · Desfoque progressivo](#kb-276)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-277 · Polígonos arredondados e morph entre formas](#kb-277)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-278 · Layouts](#kb-278)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-279 · Rolagem aninhada com o resto do gesto e a velocidade certa](#kb-279)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-280 · Plugins sem limite em toda a engine](#kb-280)**<br>🟡 medium · `epic` · 9/10 | — | — | — | — | — |
| **[KB-281 · Backends substituíveis, parte da auditoria de extensibilidade abaixo](#kb-281)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-282 · Auditoria de extensibilidade de toda a engine](#kb-282)**<br>🟡 medium · `task` · 8/10 | — | — | — | — | — |
| **[KB-283 · Binários prontos de plugins em toda plataforma](#kb-283)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-284 · Conteúdo nos plugins](#kb-284)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-285 · Plugins no playground de um site](#kb-285)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-286 · Plugins que estendem o C++ da engine também no runtime web pré-compilado](#kb-286)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-287 · Revisar este grupo inteiro no fim, item por item, conferindo que cada pedido está feito, testado e documentado](#kb-287)**<br>🟡 medium · `task` · 3/10 | — | — | — | — | — |
| **[KB-292 · Montar os dados de instância do renderizador 3D em lote](#kb-292)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-295 · Texto ao longo de caminhos, arcos e curvas 3D](#kb-295)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-296 · Texturas HDR carregadas de arquivo no 2D e no 3D](#kb-296)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-304 · Refatoração completa da IDE do playground do site, com tudo funcionando até o debug completo](#kb-304)**<br>🟡 medium · `task` · 7/10 | — | — | — | — | — |
| **[KB-319 · Juntar famílias de métodos que descrevem um só estado num método com um enum](#kb-319)**<br>🟡 medium · `refactor` · 6/10 | — | — | — | — | — |
| **[KB-336 · As árvores 3D móveis consultam tão rápido quanto o BVH estático](#kb-336)**<br>🟡 medium · `improvement` · 4/10 | — | — | — | — | — |
| **[KB-337 · O `haylen engine bench` roda os benchmarks num celular de verdade](#kb-337)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-338 · O hash FNV-1a fica num lugar só da engine](#kb-338)**<br>🟡 medium · `refactor` · 2/10 | — | — | — | — | — |
| **[KB-339 · Medir e afinar a física 2D com várias threads contra o caso de 2500 corpos ativos](#kb-339)**<br>🟡 medium · `improvement` · 3/10 | — | — | — | — | — |
| **[KB-346 · Um dia de Mac na nuvem por mês roda de uma vez todo o lote pesado da Apple](#kb-346)**<br>🟡 medium · `improvement` · 5/10 | — | — | — | — | — |
| **[KB-353 · Plugin de webview, que mostra páginas web e roda JavaScript dentro da app](#kb-353)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-368 · As ajudas que se repetem ficam num lugar só: FNV-1a, UTF-8, UTF-16 e a leitura de JSON](#kb-368)**<br>🟡 medium · `refactor` · 5/10 | — | — | — | — | — |
| **[KB-370 · O contrato de plugins com as mesmas palavras em toda linguagem, e o código nativo do app como um plugin local](#kb-370)**<br>🟡 medium · `refactor` · 6/10 | — | — | — | — | — |
| **[KB-371 · O tooling em camadas: um executor de processos, um relógio, um leitor de ELF, backends com o mesmo desenho e testes que espelham o pacote](#kb-371)**<br>🟡 medium · `refactor` · 8/10 | — | — | — | — | — |
| **[KB-377 · A linha de comando com `engine test`, `app test` e `app check` como capacidades dos backends, e a CI com todo passo nomeado](#kb-377)**<br>🟡 medium · `refactor` · 7/10 | — | — | — | — | — |
| **[KB-381 · Um dono só das fontes, texto em glyph runs e as telas da engine pelo canvas de tela](#kb-381)**<br>🟡 medium · `refactor` · 7/10 | — | — | — | — | — |
| **[KB-382 · O armazenamento com seções que cada subsistema registra, e salvar em C++ sem bloquear a thread de quadro](#kb-382)**<br>🟡 medium · `refactor` · 5/10 | — | — | — | — | — |
| **[KB-390 · A navegação e as estruturas espaciais com a mesma forma nas duas dimensões, e o algoritmo escrito uma vez](#kb-390)**<br>🟡 medium · `refactor` · 7/10 | — | — | — | — | — |
| **[KB-392 · A formatação de números, datas e listas vem do sistema, por um serviço de formatação](#kb-392)**<br>🟡 medium · `refactor` · 5/10 | — | — | — | — | — |
| **[KB-396 · Ids estáveis de assets e um cache de importação no desenvolvimento](#kb-396)**<br>🟡 medium · `feature` · 6/10 | — | — | — | — | — |
| **[KB-398 · Os testes da engine espelham o código, com um nome só para os arquivos de teste e os executores de aparelho numa pasta própria](#kb-398)**<br>🟡 medium · `refactor` · 5/10 | — | — | — | — | — |
| **[KB-406 · O dispositivo Vulkan diz que falta a área de trabalho do Windows, como o Direct3D](#kb-406)**<br>🟡 medium · `bug` · 3/10 | — | — | — | — | — |
| **[KB-408 · O site do editor web segue a versão 2 do contrato do editor](#kb-408)**<br>🟡 medium · `task` · 2/10 | — | — | — | — | — |
| **[KB-416 · O `haylen app run` reabre o app no simulador da Apple sem perder a frente para a tela inicial](#kb-416)**<br>🟡 medium · `bug` · 3/10 | — | — | — | — | — |
| **[KB-418 · Os tipos da física 3D se registram no registro de tipos](#kb-418)**<br>🟡 medium · `improvement` · 4/10 | — | — | — | — | — |
| **[KB-421 · As conclusões de troca de cena do `SceneManager` recebem um dono `core::Lifetime`](#kb-421)**<br>🟡 medium · `bug` · 3/10 | — | — | — | — | — |
| **[KB-426 · Os testes de interface do iOS rodam estáveis no runner de macOS do GitHub](#kb-426)**<br>🟡 medium · `bug` · 3/10 | — | — | — | — | — |
| **[KB-427 · O compilador de shaders reescreve `continue` e `return` dentro de laços para os alvos de GLSL ES](#kb-427)**<br>🟡 medium · `improvement` · 5/10 | — | — | — | — | — |
| **[KB-428 · A escuta do mixer ouve exatamente o que a saída da plataforma toca, mesmo com a máquina carregada](#kb-428)**<br>🟡 medium · `bug` · 4/10 | — | — | — | — | — |
| **[KB-433 · Vários motores no mesmo processo, com um app rodando dentro de outro](#kb-433)**<br>🟡 medium · `feature` · 9/10 | — | — | — | — | — |
| **[KB-434 · A vista de runtime mostra o app filho e entrega a ele o input](#kb-434)**<br>🟡 medium · `feature` · 6/10 | — | — | — | — | — |
| **[KB-436 · O hot reload informa o resultado real de cada revisão](#kb-436)**<br>🟡 medium · `improvement` · 4/10 | — | — | — | — | — |
| **[KB-438 · Ferramentas de desenvolvimento para GUI e runtimes incorporados](#kb-438)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-439 · Módulos do motor que se desligam no CMake e que um app escolhe](#kb-439)**<br>🟡 medium · `feature` · 8/10 | — | — | — | — | — |
| **[KB-446 · Ler os contatos e acertos da física 2D de um passo em lote, numa chamada só](#kb-446)**<br>🟡 medium · `improvement` · 5/10 | — | — | — | — | — |
| **[KB-461 · Os samples de stress viram uma categoria do projeto de testes, e os samples ficam organizados](#kb-461)**<br>🟡 medium · `refactor` · 6/10 | — | — | — | — | — |
| **[KB-466 · Efeitos de rich text em lote, sem alocação por glifo](#kb-466)**<br>🟡 medium · `improvement` · 4/10 | — | — | — | — | — |
| **[KB-467 · Recursos a partir de bytes e pixels em lote](#kb-467)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-468 · Ganchos de quadro e de registro que faltam ao Lua](#kb-468)**<br>🟡 medium · `feature` · 4/10 | — | — | — | — | — |
| **[KB-469 · Regras de contato por dados no 2D e no 3D](#kb-469)**<br>🟡 medium · `feature` · 6/10 | — | — | — | — | — |
| **[KB-470 · Entrada sintética e gamepads virtuais](#kb-470)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-471 · Efeitos de áudio novos e cadeias descritas por dados](#kb-471)**<br>🟡 medium · `feature` · 5/10 | — | — | — | — | — |
| **[KB-472 · Pose 3D e malhas em lote, fora da thread do quadro](#kb-472)**<br>🟡 medium · `improvement` · 4/10 | — | — | — | — | — |
| **[KB-474 · A base para uma segunda linguagem de binding](#kb-474)**<br>🟡 medium · `refactor` · 8/10 | — | — | — | — | — |
| **[KB-475 · Plugin da Steam no repositório de plugins](#kb-475)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-476 · Plugin dos serviços online da Epic no repositório de plugins](#kb-476)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |
| **[KB-515 · Bloco 39 da GUI: as ferramentas de inspeção da GUI](#kb-515)**<br>🟡 medium · `feature` · 6/10 | — | — | — | — | — |
| **[KB-001 · Arte, samples e jogos](#kb-001)**<br>🟢 low · `epic` · 9/10 | — | — | — | — | — |
| **[KB-004 · Recursos e problemas comuns de jogos 2D](#kb-004)**<br>🟢 low · `epic` · 9/10 | — | — | — | — | — |
| **[KB-005 · Os problemas mais comuns de quem faz jogos e apps 2D, cada um com uma solução da engine e um teste](#kb-005)**<br>🟢 low · `feature` · 8/10 | — | — | — | — | — |
| **[KB-288 · Documentação final e repositório sem passado](#kb-288)**<br>🟢 low · `epic` · 9/10 | — | — | — | — | — |
| **[KB-289 · README.md final, revisto quando todo o resto estiver pronto](#kb-289)**<br>🟢 low · `docs` · 3/10 | — | — | — | — | — |
| **[KB-290 · Documentação completa em docs](#kb-290)**<br>🟢 low · `docs` · 3/10 | — | — | — | — | — |
| **[KB-291 · Revisão final do AGENTS.md, do KANBAN.md, do README.md, de docs, dos comentários e de todo arquivo do…](#kb-291)**<br>🟢 low · `task` · 5/10 | — | — | — | — | — |
| **[KB-351 · As suites de testes de tipos têm nomes legíveis no CTest](#kb-351)**<br>🟢 low · `improvement` · 2/10 | — | — | — | — | — |
| **[KB-464 · Efeitos de antialiasing 3D escritos num shader, junto do KB-462](#kb-464)**<br>🟢 low · `feature` · 3/10 | — | — | — | — | — |
| **[KB-473 · Funções pequenas que faltam ao Lua](#kb-473)**<br>🟢 low · `feature` · 3/10 | — | — | — | — | — |

<!-- KANBAN:BOARD:END -->

## Cards

<!-- KANBAN:CARDS:START -->

### KB-001

- **Title:** Arte, samples e jogos
- **Status:** todo
- **Type:** epic
- **Priority:** low
- **Complexity:** 9

#### Description

A arte própria dos samples e os samples de jogos, de apps e de stress, conferidos em cada plataforma.

#### Acceptance criteria

- [ ] Todos os cartões deste épico estão em done, com a revisão final do grupo feita item por item.

#### Attachments

- None

### KB-003

- **Title:** Conferir o Tiny Island no macOS, no Mac Catalyst e no player de desktop
- **Status:** done
- **Type:** test
- **Priority:** low
- **Complexity:** 5
- **Finished:** 2026-11-26
- **Progress:** A execução completa 45739096140 no `main` (`29e7221ca`) passou no job `Mac UI tests`: o `StartTests.testPlayStartsARunOnTheIsland` no macOS e no Mac Catalyst e a conferência de fechar o Tiny Island no macOS.
- **Parent:** [KB-001 · Arte, samples e jogos](#kb-001)

#### Description

O Tiny Island já está pronto, com a arte própria do projeto: guerreiro, arqueiro, lanceiro e mago jogáveis, inimigos variados, ovelhas que dão comida, ataques com efeitos e a fogueira de partículas igual no menu e no jogo. Ele está conferido na web com WebGPU e WebGL2, no emulador Android, no player sem cabeça e nos simuladores do iPhone e do Apple TV pelo teste de UI `ui-tests/apple/StartTests.swift`. Falta só conferir o jogo no macOS, no Mac Catalyst e no player de desktop, pelo mesmo teste de UI e pela conferência de fechar o player, no runner macOS da CI e pelo mesmo executor do [KB-013](#kb-013), porque nenhuma janela de app abre no Mac do dono.

#### Acceptance criteria

- [x] Os passos do Tiny Island no macOS e no Mac Catalyst e a conferência de fechar o player passam no job `Mac UI tests` de uma execução completa da CI.

#### Attachments

- None

### KB-004

- **Title:** Recursos e problemas comuns de jogos 2D
- **Status:** todo
- **Type:** epic
- **Priority:** low
- **Complexity:** 9

#### Description

Os recursos de baixo nível que jogos e apps 2D de alto desempenho usam e os problemas mais comuns de quem os faz, cada um com uma solução da engine e um teste.

#### Acceptance criteria

- [ ] Todos os cartões deste épico estão em done, com a revisão final do grupo feita item por item.

#### Attachments

- None

### KB-005

- **Title:** Os problemas mais comuns de quem faz jogos e apps 2D, cada um com uma solução da engine e um teste
- **Status:** todo
- **Type:** feature
- **Priority:** low
- **Complexity:** 8
- **Parent:** [KB-004 · Recursos e problemas comuns de jogos 2D](#kb-004)

#### Description

Os problemas mais comuns de quem faz jogos e apps 2D, cada um com uma solução da engine e um teste. Existe: a lista de 93 problemas com código (`PHY`, `GFX`, `INP`, `GUI`, `AUD`, `PRF`, `LOD`, `SAV` e `SYS`), com as soluções e os testes de física, input de jogos de ação, áudio, saves, interface e sistema, entre elas a ordem estável de desenhos com o mesmo y por `sortId` (`GFX-08`, `SPR-006`), a pinça que gira e move com dois dedos (`INP-06`, `INP-004`), o estado de retomada do app que o sistema encerrou em segundo plano (`SYS-04`, `FIL-008`), a tradução pseudo que mostra texto que transborda ou que não passou pelo catálogo e o rótulo que encolhe o texto para caber (`GUI-06`, `LOC-008`), o grão e o dithering contra as faixas dos degradês (`GFX-10`, `EFX-005`), e o guia explica a coleta de lixo geracional do Lua (`PRF-01`), o mundo grande com origem local (`GFX-16`), o mundo do Tiled em streaming (`LOD-03`) e as teclas que o teclado não reporta juntas (`INP-01`). Ficam sem solução própria da engine: um filtro de pixel art para sprites girados (`GFX-05`, o canvas de baixa resolução cobre o caso comum), a troca do vsync em execução (`GFX-06`, que pede suporte em cada dispositivo de GPU, enquanto o limite de quadros em execução existe em `window.setFrameRate`), o ajuste do tempo do quadro ao intervalo da tela (`GFX-07`), fontes em bitmap por tamanho (`GFX-11`, o `pixelSnap` cobre o texto pequeno), a tabela de mapeamento de controles (`INP-03`, cada plataforma já entrega o layout padrão), a latência de quadros na fila da GPU (`INP-07`), os avisos de trocas de textura no overlay, as tabelas de resultado reaproveitadas nas consultas de física e a visão de overdraw (`PRF-02`, `PRF-03` e `PRF-05`), o tempo de upload de cada asset (`LOD-02`) e a simulação de outra taxa de quadros (`SYS-01`). Falta: pôr no repositório a lista dos 93 problemas com a solução e o teste de cada um, como a tabela de `docs/2d/physics.md`, já que ela só existe fora do repositório, e dar um teste no projeto de testes a `PHY-07`, `PHY-25`, `PHY-26`, `PHY-28`, `PHY-29`, `PHY-30`, `GFX-13`, `GFX-16`, `INP-02`, `PRF-01` e `SYS-02`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-006

- **Title:** Fechamento da plataforma em SDL3 e da RHI
- **Status:** todo
- **Type:** epic
- **Priority:** high
- **Complexity:** 9

#### Description

Os aparelhos, os drivers e as plataformas da camada em SDL3 e da RHI, e a revisão final do que elas entregam. Os testes em máquinas que cobram por hora rodam juntos, numa sessão só por rodada, com as máquinas desligadas e conferidas logo depois.

#### Acceptance criteria

- [ ] Todos os cartões deste épico estão em done, com a revisão final do grupo feita item por item.

#### Attachments

- None

### KB-007

- **Title:** Rodar os recursos de janela, texto e plataforma do Windows e do Linux numa máquina real, alugada na AWS ou na…
- **Status:** done
- **Type:** feature
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-25
- **Progress:** Pronto em máquinas reais. No Windows com NVIDIA T4, o projeto de testes inteiro roda numa janela com `--run-all`, 469 testes sem falha no Direct3D 12, no Direct3D 11, no Vulkan e no OpenGL, e os testes de GPU passam nas quatro APIs; no Windows 11 da Azure passam os 3013 testes da engine, os de GPU no WARP, os seis testes de UI e o instalador. No Linux com T4, 468 testes sem falha no Vulkan e no OpenGL, no X11 e no Wayland com o Weston, com texto, o japonês do IBus Mozc, colar, Unicode e links pelo AT-SPI e pelo D-Bus, e o `.deb` e o AppImage instalam, rodam e fecham. As correções estão no `main` (`82d6320db`, `d47a518fc`, `bd8cd9c4b`, `b44dc00e3`, `043086853`, `c1e629939`), e todas as máquinas da nuvem foram apagadas e conferidas. O bloqueio do quadro no Wayland com a tela apagada ficou no [KB-316](#kb-316).
- **Parent:** [KB-006 · Fechamento da plataforma em SDL3 e da RHI](#kb-006)

#### Description

Rodar os recursos de janela, texto e plataforma do Windows e do Linux numa máquina real, alugada na AWS ou na Azure ou à mão, por testes automáticos, como o `docs/tools/hardware-testing.md` descreve, já que o CI roda neles só os testes da engine.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-008

- **Title:** Enviar só a região alterada de uma textura dinâmica
- **Status:** done
- **Type:** feature
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-11-25
- **Progress:** No `main` (`d92254a77` a `fa2b9ea0c`): o `ImageWrite` leva o retângulo que mudou, cada dispositivo copia só esse retângulo, e o renderer, o texto e a UI juntam as mudanças do frame. O OpenGL ES do SwiftShader 4.0.0, que o emulador Linux da CI usa, faz a profundidade de 32 bits em ponto flutuante como `GL_DEPTH32F_STENCIL8` pela tabela de problemas de driver, com o teste `DriverIssuesTest.MakesFloatDepthWithStencilOnlyOnTheOpenGlEsOfSwiftShader4`. A execução completa 45677308881 do branch passou em todos os jobs menos nas duas falhas que o `main` também tinha e já corrigiu (INP-002 e o teste japonês do Mac), com os testes de GPU novos no Metal, Direct3D 11, Direct3D 12, Vulkan do Linux e do Android, OpenGL do Linux e OpenGL ES do emulador.
- **Parent:** [KB-006 · Fechamento da plataforma em SDL3 e da RHI](#kb-006)

#### Description

Enviar só a região alterada de uma textura dinâmica. Um atlas de fontes ou da UI alterado sobe todos os pixels, uma vez por frame, no `writeImages` do dispositivo de GPU, porque o `gpu::Device::ImageWrite` leva a imagem inteira. Falta o `ImageWrite` levar o retângulo que mudou, cada dispositivo copiar só esse retângulo, e o renderer, o sistema de texto e a UI juntarem as mudanças do frame em retângulos, com testes no `gpu::NullDevice` e nos testes de GPU.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-009

- **Title:** Revisar de novo, item por item, a camada de plataforma em SDL3, a RHI, os dispositivos de GPU e os testes em…
- **Status:** done
- **Type:** task
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-25
- **Progress:** A revisão terminou: dos cerca de 45 candidatos, os sete corrigidos estão no `main` desde `fa2b9ea0c`, com a execução completa 45677308881, e os confirmados que faltam corrigir estão nos cartões KB-321 a KB-324. Um foi descartado de propósito, a sessão Wayland sem tela que lança um erro claro. A revisão também listou o que falta à RHI para a fase 1 do 3D, como compute, desenhos indiretos, anexos de profundidade em camadas, vistas de sub-recursos, formatos comprimidos, swapchain sRGB e HDR, cache de pipelines e consultas, que os cartões KB-045 a KB-065 cobrem.
- **Parent:** [KB-006 · Fechamento da plataforma em SDL3 e da RHI](#kb-006)

#### Description

Etapa: Revisão final.

Revisar de novo, item por item, a camada de plataforma em SDL3, a RHI, os dispositivos de GPU e os testes em aparelhos e drivers, conferindo que cada pedido está feito, testado e documentado, e só então marcar.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-010

- **Title:** Estabilização do texto, da ferramenta, dos samples e revisão geral
- **Status:** todo
- **Type:** epic
- **Priority:** high
- **Complexity:** 9

#### Description

A estabilização da entrada de texto, do comando `haylen`, dos templates, dos plugins, dos samples e do código da engine, com cada ponto implementado, testado nas plataformas que afeta e documentado.

#### Acceptance criteria

- [ ] Todos os cartões deste épico estão em done, com a revisão final do grupo feita item por item.

#### Attachments

- None

### KB-011

- **Title:** Limpeza de legibilidade em todos os arquivos da engine
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 3
- **Parent:** [KB-010 · Estabilização do texto, da ferramenta, dos samples e revisão geral](#kb-010)

#### Description

Etapa: Código e revisão geral.

Limpeza de legibilidade em todos os arquivos da engine: blocos de responsabilidades diferentes separados por uma linha vazia, nada embolado, funções com começo, meio e fim claros, comentários só onde fazem falta, sem mudar comportamento.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-012

- **Title:** O AGENTS.md com tudo o que for relevante do que este grupo muda no projeto
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 3
- **Parent:** [KB-010 · Estabilização do texto, da ferramenta, dos samples e revisão geral](#kb-010)

#### Description

Etapa: Código e revisão geral.

O `AGENTS.md` com tudo o que for relevante do que este grupo muda no projeto.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-013

- **Title:** Conferir a entrada de texto no Windows (numa VM da Azure) e no Mac Catalyst por testes automáticos
- **Status:** done
- **Type:** task
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-26
- **Progress:** O Windows 11 passou 15 rodadas seguidas da entrada de texto, 75 de 75 testes (`fe87fb192`). A execução completa 45739096140 no `main` (`29e7221ca`) passou nos 6 testes de texto e de teclas do macOS e nos 6 do Mac Catalyst: digitar, apagar, segurar Backspace, compor com o método de entrada japonês, colar sobre a seleção e trocar de campo com o Tab.
- **Parent:** [KB-010 · Estabilização do texto, da ferramenta, dos samples e revisão geral](#kb-010)

#### Description

Etapa: Código e revisão geral.

Conferir a entrada de texto no Windows (numa VM da Azure) e no Mac Catalyst por testes automáticos: digitar, apagar, segurar Backspace, compor com método de entrada, colar sobre seleção e trocar de campo.

A complexidade é uma estimativa provisória pelo tamanho do item.

Decisão do dono: testes de UI do macOS e do Mac Catalyst por XCUITest num runner macOS do GitHub, só na execução completa, e um executor do Windows em Python pela UI Automation numa máquina da Azure por cerca de uma hora, apagada logo depois.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-014

- **Title:** Escrever TextInputTests.kt em samples/tests/ui-tests/android, como o TextInputTests.swift da Apple
- **Status:** done
- **Type:** feature
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-24
- **Parent:** [KB-010 · Estabilização do texto, da ferramenta, dos samples e revisão geral](#kb-010)

#### Description

Os testes de entrada de texto do Android (`TextInputTests.kt`) conferem no emulador que cada tecla do teclado digita uma vez e Delete apaga, que o teclado fica ao tocar o campo de novo e volta depois do Back e do Home, e que o texto e o teclado ficam quando o aparelho gira: o executor dos testes de UI do Android gira o emulador pelo console quando o teste pede, pelo acelerômetro, que é como o Android gira um app de paisagem.

#### Acceptance criteria

- [x] Os quatro testes passam no emulador headless Pixel_10a (commits `f713dee80` e `611cf76a5`).

#### Attachments

- [Testes](docs/tools/testing.md)

### KB-015

- **Title:** Testes de UI de PLG-023 em samples/tests/ui-tests/apple e samples/tests/ui-tests/android, que conferem que os…
- **Status:** done
- **Type:** test
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-24
- **Parent:** [KB-010 · Estabilização do texto, da ferramenta, dos samples e revisão geral](#kb-010)

#### Description

Os testes de UI do PLG-023 leem as data views pelo app: a parte nativa (Swift ou Kotlin) preenche 30 quadros em views de 230400 bytes que a textura envia no lugar, e soma a view de 4096 bytes do app, que o Lua lê de volta da mesma memória.

#### Acceptance criteria

- [x] `DataViewTests.swift` e `DataViewTests.kt` passaram no simulador do iPhone 17e, no do Apple TV 4K e no emulador Android (commit `1cc0250ec`).

#### Attachments

- [Testes](docs/tools/testing.md)
- [Projeto de testes](samples/tests/README.md)

### KB-016

- **Title:** O check da web confere o carregamento
- **Status:** done
- **Type:** feature
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-11-24
- **Parent:** [KB-010 · Estabilização do texto, da ferramenta, dos samples e revisão geral](#kb-010)

#### Description

A página web carrega na ordem certa e o check da web confere: a porcentagem só cresce e chega a 100% quando o splash termina, o logo aparece desde a primeira pintura e chega antes do `haylen.wasm` e do pacote, e uma página sem `#splash-logo` mostra a barra e nenhuma imagem. O `WebStartReport` guarda essas conferências, que o check de início de todo app e o nono check da web, "loading", usam.

#### Acceptance criteria

- [x] `WebStartReportTest` com relatórios fora de ordem, e `haylen test --target web --shard 9/9` passou no Chrome headless em WebGPU (commit `36015b870`).

#### Attachments

- [Testes](docs/tools/testing.md)

### KB-017

- **Title:** Testes pytest das referências de plugins por repositório git (git, ref e path) e do haylen.lock
- **Status:** done
- **Type:** test
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-11-24
- **Parent:** [KB-010 · Estabilização do texto, da ferramenta, dos samples e revisão geral](#kb-010)

#### Description

Os plugins vindos de repositório git têm testes com repositórios git locais de verdade: `plugin add --reference` fixa o commit e os builds o mantêm enquanto o ramo anda, `plugin update` move o pin, um build Release recusa um plugin sem pin, um pin de outra ref não fixa nada, um `path` que sai do checkout é recusado e `plugin list` diz de onde vem cada plugin. A mensagem do `--path` que escapa diz `The option "--path" names …`.

#### Acceptance criteria

- [x] `PluginRepositoriesTest` em `tools/tests/plugins/test_plugin_repositories.py`, 10 testes (commit `6263160c3`).

#### Attachments

- [Testes](docs/tools/testing.md)

### KB-018

- **Title:** Medir as texturas de hoje nos aparelhos modestos, como a base de comparação do item de KTX2 e Basis Universal…
- **Status:** done
- **Type:** feature
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-25
- **Progress:** Medido no AWS Device Farm com as 51 imagens PNG do Tiny Island (6,6 MB, 69,3 MB em RGBA8 com mipmaps) e as 12 fotos JPEG do app de fotos (3,4 MB, 37,7 MB): no Pixel 3a com Adreno 615 e Vulkan, o PNG carrega em 411 ms frio e 304 ms quente e o JPEG em 203 ms e 236 ms; no Galaxy A14 5G com Mali-G57 e Vulkan, 472 ms e 243 ms e 178 ms e 169 ms; e no Galaxy Tab A7 Lite com PowerVR GE8320 e OpenGL ES, 1149 ms e 771 ms e 469 ms e 392 ms. A tabela e a memória de GPU estão em `docs/graphics/rendering.md` (`194914327`), como a base de comparação das texturas comprimidas.
- **Parent:** [KB-010 · Estabilização do texto, da ferramenta, dos samples e revisão geral](#kb-010)

#### Description

Etapa: Código e revisão geral.

Medir as texturas de hoje (PNG e JPEG: tamanho no pacote, tempo de carga e memória da GPU) nos aparelhos modestos, como a base de comparação do item de KTX2 e Basis Universal do grupo BD, que traz o KTX2 a toda plataforma, e registrar os números em `docs/graphics/rendering.md`, ao lado dos do KTX2 quando ele entrar.

A complexidade é uma estimativa provisória pelo tamanho do item.

Decisão do dono: a medição roda em celulares modestos alugados no AWS Device Farm, num lote só e apagado depois, sem usar os aparelhos do dono.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-019

- **Title:** Teste de regressão do cartão de destaque do music-streaming numa janela de iPad mini em retrato, conferindo…
- **Status:** done
- **Type:** test
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-24
- **Parent:** [KB-010 · Estabilização do texto, da ferramenta, dos samples e revisão geral](#kb-010)

#### Description

O cartão de destaque do app de música mantém os textos e a ilustração separados num iPad mini em retrato: a descrição, que quebra na coluna de texto, tem ao menos 280 unidades, e a linha da ilustração fica entre o botão de tocar e a prateleira seguinte.

#### Acceptance criteria

- [x] `FeaturedCardTests.swift` passou no simulador do iPad mini (A17 Pro) em retrato, com a captura conferida (commit `ea3447d28`).

#### Attachments

- [README do app de música](samples/apps/music-streaming/README.md)

### KB-020

- **Title:** Revisar este grupo inteiro no fim, item por item, conferindo que cada pedido está feito, testado e documentado
- **Status:** todo
- **Type:** task
- **Priority:** high
- **Complexity:** 3
- **Parent:** [KB-010 · Estabilização do texto, da ferramenta, dos samples e revisão geral](#kb-010)

#### Description

Etapa: Código e revisão geral.

Revisar este grupo inteiro no fim, item por item, conferindo que cada pedido está feito, testado e documentado.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-021

- **Title:** Estabilização do tooling, da CI e das ferramentas de desenvolvimento
- **Status:** todo
- **Type:** epic
- **Priority:** high
- **Complexity:** 9

#### Description

A estabilização que fica depois da reestruturação do tooling, da CI e das ferramentas de desenvolvimento: as conferências dos grupos anteriores, os testes das bibliotecas Android e a API pública do `DebugPlugin`.

#### Acceptance criteria

- [ ] Todos os cartões deste épico estão em done, com a revisão final do grupo feita item por item.

#### Attachments

- None

### KB-022

- **Title:** Concluir os itens abertos do grupo BA e conferir contra o código a engine sem APIs de sistema, o ciclo de…
- **Status:** testing
- **Type:** feature
- **Priority:** high
- **Complexity:** 3
- **Progress:** No `main`, em quatro commits:
  - `74a2e54d0`: todas as corrotinas param quando o orçamento de execução acaba;
  - `4ba201113`: uma página web só roda em desenvolvimento quando pede;
  - `d56c52eea`: a tela de uma janela do visionOS acompanha o tamanho dela, e o `window.setFrame` a dimensiona pelo `port::WindowSizeService`;
  - `c23c8e6da`: o `docs/core/lifecycle.md` diz de onde vem cada evento em cada plataforma, com uma tabela do visionOS.

Cada correção tem um teste que falha sem ela: o `ExecutionBudgetTest.StopsTheCoroutinesThatWaitedWhileItRanOut`, o passo do editor web nos modos de página e Worker e o `WindowDisplayTests` no simulador do Vision Pro. A engine sem APIs de sistema e a localização batiam com o código. As verificações passaram: 3075 testes da engine no Mac, o formato e o pytest. Falta a execução completa da CI.
  - C1: uma página web que só nomeia o servidor de desenvolvimento, sem `Module.haylen.development` igual a `true`, roda em desenvolvimento, e não pode.
  - C2: depois que o orçamento de execução acaba, as corrotinas que já existiam ainda rodam até 399 instruções.

Na documentação, `docs/core/lifecycle.md` ganha várias correções:
  - as tabelas de eventos por plataforma passam a ter a simulação de dobra e da área segura, o `haylen.quit()`, as fontes que faltavam e os eventos que nenhuma tabela listava;
  - entra uma tabela do visionOS;
  - a regra de janela escondida dos desktops fica correta.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

Etapa: Conferências.

Concluir os itens abertos do grupo BA (revisão visual, legibilidade, `AGENTS.md` e conferência final) e conferir contra o código a engine sem APIs de sistema, o ciclo de vida, a localização de idioma e as ferramentas de desenvolvimento.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-023

- **Title:** Os testes instrumentados das bibliotecas Android rodam pelo haylen test --target android no emulador e num…
- **Status:** done
- **Type:** feature
- **Priority:** high
- **Complexity:** 5
- **Progress:** O passo `Tests of the Android libraries` do job `Android GPU tests` passou na execução completa da CI 45507380483.
- **Finished:** 2026-11-24
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

Etapa: Testes.

Os testes instrumentados das bibliotecas Android (`engine/platform/android/haylen/src/androidTest`, como `HaylenAccessibilityTreeTest`) rodam pelo `haylen test --target android` no emulador e num passo do job `android-gpu` da CI. Existe: `haylen test --libraries --target android` (`AndroidLibraryTests`) compila o player para o ABI do aparelho numa árvore própria e roda pelo Gradle as tarefas `:haylen:testDebugUnitTest`, com os testes de `src/test` no Java desta máquina, como o `HaylenTouchpadSwipeTest`, e `:haylen:connectedDebugAndroidTest` só no aparelho de `--device` ou num emulador que ele abre, e o job `android-gpu` roda esse passo depois dos testes de GPU. Falta: a primeira rodada no emulador e na CI.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-024

- **Title:** Tirar os ganchos de teste da API pública do DebugPlugin
- **Status:** done
- **Type:** refactor
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-11-24
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

A API pública do `DebugPlugin` não tem ganchos de teste. O inspetor atualiza pelo relógio da engine (`engine.getClock().getUnscaledDelta()`), cada janela de depuração entra na árvore de acessibilidade como um diálogo com o seu título e a linha de estado do inspetor entra como texto, e o `UiPlugin` publica a árvore no `endFrame`, depois que todo plugin desenhou a sua UI.

#### Acceptance criteria

- [x] O `setInspectorClock` e o `getInspectorLine` não existem no repositório (commit `bd59c26d0`).
- [x] O `InspectorWindowTest.TellsWhatAnEditChangedOrWhyItFailed` lê a linha pela árvore de acessibilidade, e o `DrawsTheSameRowsWithoutAllocating` avança o relógio pela fixture.
- [x] Os dois programas de teste, a conferência de formato e o pytest passam sem aviso.

#### Attachments

- [Referência de `haylen.debug`](docs/lua-api/debug.md)

### KB-025

- **Title:** O mouse às vezes para por alguns segundos e a janela deixa de receber eventos enquanto um jogo roda: achar a…
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-11-24
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

O mouse não para por erro da engine: uma janela só recebe o movimento do mouse enquanto o cursor está sobre ela ou com um botão pressionado, em todo sistema, e o paddle parava quando o cursor saía da janela. A fila de eventos e a thread do quadro nunca param por segundos, e os quadros longos com a máquina carregada vêm do sistema tirando a CPU da thread do quadro, como as medições do cartão mostram.

#### Acceptance criteria

- [x] `MouseMotionTest` manda movimento a 1 kHz pela fila do SDL por 4 s e exige o movimento em todo quadro, nenhum evento perdido e nenhuma espera de 250 ms ou mais (commit `6b7a63687`).

#### Attachments

- [Entrada](docs/input/input.md)

### KB-026

- **Title:** No Apple TV, o analógico de um gamepad não sobe nos menus (só o direcional sobe)
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-24
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

O analógico de um gamepad move o foco da UI nas quatro direções, também inclinado para cima com um pouco de lado, com o limiar e a repetição do direcional: o foco anda pelo eixo mais inclinado. No simulador do iOS, um `GCVirtualController` prova o caminho dos controles da Apple, o mesmo do tvOS, que não tem controle virtual.

#### Acceptance criteria

- [x] `FocusTest.MovesInEveryDirectionWithTheStick` e `RepeatsWithTheStickAsWithTheDirectionalPad` (commit `2d9d321f3`).
- [x] O teste INP-015 e `StickFocusTests` passam no simulador do iOS com o controle virtual (commit `611cf76a5`).

#### Attachments

- [UI](docs/ui/ui.md)
- [Testes](docs/tools/testing.md)

### KB-027

- **Title:** Vários gamepads ao mesmo tempo sem perder nada em toda plataforma
- **Status:** done
- **Type:** feature
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-11-25
- **Progress:** A execução completa 45675552203 no `main` (`eeb113a58`) passou nos jobs da web, com a verificação de página dos gamepads nos modos de página e Worker, e nos jobs do SDL, do iOS e do Linux.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

Etapa: Testes.

Vários gamepads ao mesmo tempo sem perder nada em toda plataforma: cada controle com o seu id estável, conectar e desconectar no meio do jogo, o mapa de ações por jogador, a vibração e os sensores de cada controle e o foco da UI do controle certo, testados com controles virtuais (os controles virtuais do SDL nos desktops e na web, o `GCVirtualController` na Apple e os dispositivos de entrada do emulador no Android), já que o dono não tem vários controles para testar.

A complexidade é uma estimativa provisória pelo tamanho do item.

Decisão do dono: opção A: dois `GCVirtualController` no simulador do iOS mantêm os jogadores separados.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-028

- **Title:** Nada silenciado
- **Status:** done
- **Type:** refactor
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-11-24
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

Nada fica silenciado no código da engine: as flags que escondiam campos sem inicializar saíram com a engine corrigida, e os avisos do código das dependências são ignorados só onde aparecem, o falso positivo do GCC no `lstrlib.c` do Lua no link com LTO e o C4702 do MSVC nas funções do Clipper2, como o `AGENTS.md` e `docs/tools/build.md` dizem. O código Metal gerado pelo compilador de shaders sem `#pragma` é o cartão do repositório irmão.

#### Acceptance criteria

- [x] A execução completa `45469392035` passou no Windows com o Clipper2 coberto só nas funções dele e no Linux com LTO.

#### Attachments

- [Build](docs/tools/build.md)

### KB-029

- **Title:** Gravar o áudio do app
- **Status:** testing
- **Type:** feature
- **Priority:** high
- **Complexity:** 3
- **Progress:** No `main` em `98d187d89`. O `audio.tapMaster` entrega o som mixado do barramento principal, o mesmo que a saída toca em toda plataforma, inclusive pelo `port::AudioOutput`. Ele usa um anel sem trava que não aloca nem bloqueia a linha do áudio, e o Lua o lê uma vez por quadro, em texto ou num `FloatBuffer`. Ele não toca em código da Apple. A verificação passou no Linux: o GCC, o clang, o sanitizer de endereços com o clang e o de threads com o GCC, com avisos como erros, e depois do rebase o GCC e o clang com 3152 de 3152 testes, o pytest e o formato. Falta a execução completa da CI.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

Etapa: Testes.

Gravar o áudio do app: um tap no barramento principal do mixer entrega as amostras mixadas a quem as pede, em C++ e em Lua (`audio.tapMaster`), para gravar o som junto com uma captura de tela ou mandar o áudio a um plugin, sem custo quando ninguém escuta. Testes de engine no mixer sem dispositivo, Lua e a referência em `docs/lua-api/audio.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-030

- **Title:** Seleção de objetos na tela e gizmos no inspetor de desenvolvimento
- **Status:** testing
- **Type:** feature
- **Priority:** high
- **Complexity:** 3
- **Progress:** No `main` em `a0b92f9c1`. No desenvolvimento, `debug.setPicking(true)` ou a caixa do inspetor seleciona com um toque o sprite ou o nó de cima. Os gizmos de mover, girar e escalar editam pelo mesmo caminho do inspetor, e o registro de seleção serve para as duas dimensões. Ele não toca em código da Apple. A verificação passou no Linux: o GCC, o clang, o sanitizer de endereços com o clang e o de threads com o GCC, com avisos como erros, e depois do rebase o GCC e o clang com 3152 de 3152 testes, o pytest e o formato. Falta a execução completa da CI.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

Etapa: Testes.

Seleção de objetos na tela e gizmos no inspetor de desenvolvimento: clicar num nó ou sprite do app o seleciona no inspetor e mostra gizmos de mover, girar e escalar, com a edição aplicada pelo mesmo caminho das edições do inspetor. Testes de engine e a documentação em `docs/lua-api/debug.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-031

- **Title:** Suporte 3D e XR
- **Status:** todo
- **Type:** epic
- **Priority:** medium
- **Complexity:** 9

#### Description

O 3D e o XR da Haylen cobrem todas as capacidades das engines de referência, e mais, como uma engine 3D completa e profissional que não compete com as maiores engines comerciais, multiplataforma, modular e extensível por plugins nativos e por plugins em Lua, com a física 3D pela Jolt Physics. O glTF 2.0 é o único formato de modelo, com o GLB acima de tudo, o metro é a unidade do 3D e o 2D guarda as suas unidades.

**Convenções do 3D e do XR, que valem para todos os itens abaixo**

XR: a engine tem o núcleo de XR (sessões, visões estéreo, pose da cabeça, controles como dispositivos de entrada, âncoras locais, limites da área de jogo, modo de mistura com o ambiente e a composição no compositor de cada runtime), porque é saída de vídeo e entrada como janelas e gamepads. Tudo o que uma plataforma protege por permissão ou que vem de um SDK de terceiros (rastreamento de mãos, olhar, rosto e corpo, câmera de passthrough, planos e malhas do ambiente, âncoras persistentes, AR de celular com ARKit e ARCore) entra por plugins nativos do repositório irmão de plugins, que implementam o ponto de extensão `xr::Extension` ou `xr::Runtime` e são donos da permissão pelo contrato de permissões.

Modelos 3D das amostras e dos dados de teste: nascem de ferramentas do repositório em `tools/` que escrevem GLB, como as ferramentas de PNG, com texturas pintadas pelo `codex` com `$imagegen` no estilo do guia da Tiny Island, e as fixtures de teste ficam em `engine/tests/data/gltf/` com nomes em dash-case.

Módulos: a lista `modules` do `haylen.json` (por exemplo `physics3d`, `navigation3d` e `xr`) diz os módulos que o app liga, a ferramenta a resolve, o app liga só os módulos pedidos e as suas dependências, e um `require` de módulo não ligado falha com um erro claro. A regra vale também para os módulos 2D.

Física 3D: a Jolt Physics em precisão simples, com o deslocamento da origem de `nodes3d` para mundos grandes, e determinismo na mesma plataforma e no mesmo binário (o hash de estado igual entre execuções).

Android XR: o mesmo APK de celulares, tablets e TV declara o OpenXR como recurso opcional e abre a sessão imersiva só onde o aparelho tem o runtime, pela regra de um APK. As checagens que pedem hardware de XR (Apple Vision Pro, um headset Android XR ou um headset OpenXR de PC) ou a imagem do emulador de Android XR, que só o dono instala, ficam registradas como não executadas enquanto não houver o aparelho, a imagem ou o aluguel.

Áudio binaural (HRTF): convolução própria no mixer da engine com um conjunto de respostas de cabeça de domínio público, com a licença no repositório, igual em todas as plataformas.

Leitor de glTF: leitor próprio em `haylen::gltf` sobre o nlohmann/json e o `io::PackageReader`, com cada offset e cada contagem conferidos como entrada hostil e com fuzzer, como todo formato binário.

Formato dos modelos: o glTF 2.0 é o único formato de modelo da Haylen, sem formato de modelo próprio. O asset `model` lê só `.glb` e `.gltf`, com 100% do glTF 2.0 (o núcleo inteiro, todas as extensões ratificadas do registro do Khronos e as EXT que a lista nomeia), provado pelos modelos de exemplo e pelo validador oficiais na CI: o GLB acima de tudo (o contêiner binário com o pedaço JSON do glTF e o pedaço binário com os buffers e as imagens) e também o `.gltf` em texto com os seus buffers e as suas imagens em arquivos ao lado, sempre dentro do pacote, ou em URIs `data:` com limite, em metros como o glTF mede. O runtime lê como vem qualquer glTF 2.0 válido, e a preparação de modelos é recomendada e nunca exigida. A ferramenta de importação recebe glTF e GLB direto e converte todo outro formato para GLB pelo Blender rodado sem janela, o único conversor, que lê o que o Blender importa sem extensões (FBX, OBJ com MTL, STL, PLY, USD com USDA, USDC e USDZ, Alembic, `.blend` e BVH), e depois otimiza o GLB, de modo que a Haylen não tem importador próprio desses formatos. Todo outro formato chega a um app de um só destes dois jeitos: a importação o converte para GLB na máquina do desenvolvedor durante a preparação, ou um plugin do app o carrega em tempo de execução. Os exportadores em tempo de execução escrevem GLB, e a ferramenta exporta pelo Blender os outros formatos que um item pede, como o USDZ da pré-visualização de AR do iOS. Nas imagens, o WebP tem suporte em todo lugar, como asset de imagem e dentro do glTF pelo `EXT_texture_webp`, e o AVIF não tem: um glTF que exige o `EXT_texture_avif` falha com a frase que nomeia o formato de imagem, e um que só o oferece como alternativa carrega a imagem que declara como reserva.

Blender na CI: os testes de todo push leem gravações do Blender (a linha de comando que a ferramenta monta e o GLB que ele devolve para cada fixture), como os testes dos backends leem as ferramentas nativas gravadas, e a conversão real roda num passo da matriz completa, rodada à mão, no job `tests` do Linux, sem display, com a versão do Blender fixada com SHA-256 no arquivo oficial de releases e guardada no bucket `haylen-ci` sob `tools/` como as outras ferramentas que os builds baixam, convertendo as fixtures dos formatos comuns, que o próprio Blender gera dos GLB do repositório. Os formatos que o Blender sem extensões não leva a um GLB chegam por plugins, por um carregador em tempo de execução ou por um conversor de importação, pela regra do grupo BI de que um plugin acrescenta qualquer capacidade: os modelos Collada, 3MF, 3DS, VRML e X3D, LWO, MD2, AMF, KMZ, 3DM, LDraw, voxels VOX, moléculas PDB e G-code, os caches de pontos MDD, os materiais MaterialX em `.mtlx` (que um plugin converte para um `.materialgraph` ou para os procedurais do glTF), os volumes NRRD e VTK, os splats SPZ (que o Blender lê, mas cujo GLB não guarda os splats), SPLAT e KSPLAT, as nuvens de pontos PCD e XYZ e as imagens DDS, PVR, KTX1, TIFF, JPEG XL e Ultra HDR.

Nomes por dimensão: os tipos que existem nas duas dimensões levam `2D` ou `3D` (`Ray2D` e `Ray3D`, `Segment2D` e `Segment3D`, `Spline2D` e `Spline3D`, `Geometry2D` e `Geometry3D`, `RayHit2D` e `RayHit3D`, `PoissonDisk2D` e `PoissonDisk3D`, `Noise2D` e `Noise3D`, `Transform2D` e `Transform3D`), os tipos de uma dimensão só têm nome simples (`Box`, `Capsule`, `Triangle`, `Plane`, `Sphere`, `Obb` e `Frustum`), os vetores e as matrizes levam o número de componentes (`Vec2`, `Vec3`, `Mat3` e `Mat4`), e os nomes Lua acompanham (`m.ray3d`, `m.spline2d`, `m.box`).

Os itens abaixo ficam por fase, e cada um é um bloco de trabalho que um agente implementa sem precisar de outro documento. Convenções da lista: "todas as plataformas" quer dizer macOS, Windows, Linux, iOS e iPadOS, Mac Catalyst, tvOS, visionOS, Android (celular, tablet e TV) e web, mais um port pelo contrato de ports. "Todas as APIs" quer dizer Metal, Direct3D 12, Direct3D 11, Vulkan, OpenGL, OpenGL ES, WebGPU e WebGL2, e o dispositivo de um port. O "nível portátil" é o que roda sem compute nem storage (WebGL2 e OpenGL ES 3.0) e o "nível moderno" usa compute, storage e draws indiretos onde a API tem. Os testes "CPU" são GoogleTest sem GPU em `engine/tests/3d/<contexto>/` ou `engine/tests/<contexto>/`, os testes "NullDevice" rodam o motor headless com o `gpu::NullDevice` conferindo a sequência de chamadas, os testes "GPU" são casos do `haylen-gpu-tests` com imagens de referência em `engine/tests/data/gpu/3d/` em todas as APIs que a CI roda (lavapipe, llvmpipe, WARP, Metal, o emulador Android e o Chrome sem janela com WebGPU e WebGL2), os testes "Lua" rodam o binding pelo motor headless, e "projeto de testes" é uma categoria 3D de `samples/tests` com o código de cada teste. As categorias 3D do projeto de testes são G3D, M3D, L3D, MDL, A3D, N3D, NAV, S3D, E3D, TER, P3D, XRS e HYB. Pronto quer dizer implementado em C++, exportado para Lua, testado nesses níveis, documentado (guia em `docs/3d/` ou `docs/xr/` e referência em `docs/lua-api/`) e conferido nas plataformas que o item toca, com capturas comparadas antes e depois quando muda o que se vê. Todo item de subsistema entra com o seu ponto de extensão para plugins, pelo registro ou pela interface que as suas partes embutidas usam, como diz a seção de extensibilidade, e com o seu teste no plugin de demonstração.

Onde fica cada seção, para o que o item não diz de outro jeito: as classes C++ ficam em `engine/include/haylen/3d/<contexto>/` e `engine/src/3d/<contexto>/` no namespace `haylen::<contexto>3d`, o binding Lua fica em `engine/lua/src/3d/<contexto>/` no namespace `haylen::lua::<contexto>3d`, os testes CPU em `engine/tests/3d/<contexto>/` e os testes Lua em `engine/lua/tests/3d/<contexto>/`. Fundações: `haylen::math` (`engine/include/haylen/math/`, Lua `haylen.math`, binding em `engine/lua/src/math/`), os guias `docs/core/math.md` e `docs/3d/coordinates.md` e a referência `docs/lua-api/math.md`, as partes de núcleo nos contextos que já existem (`core`, `platform`, `input`, `window`), e os testes do projeto de testes na categoria G3D, ou na categoria 2D do contexto que o item muda (INP, PLT, ACC). RHI e grafo de render: `haylen::gpu` (`engine/src/gpu/<api>/`, com o `gpu::NullDevice` e o dispositivo do port de teste) e `haylen::graphics` (`engine/include/haylen/graphics/`, Lua `haylen.graphics` em `engine/lua/src/graphics/`), os guias `docs/graphics/rhi.md` e `docs/graphics/rendering.md` e a referência `docs/lua-api/graphics.md`, com os testes de GPU no `haylen-gpu-tests`, o teste do projeto de testes na categoria `shaders` (SHD) ou `graphics-3d` (G3D) e a composição de 2D, 3D, UI e saídas no mesmo quadro na categoria HYB. Compilador de shaders: o repositório irmão do compilador e `engine/shaders/3d/`, com o guia `docs/graphics/shaders.md` e `docs/3d/shaders.md`. Renderizador 3D e materiais: `haylen::graphics3d` (`3d/graphics/`, Lua `haylen.graphics3d`), os guias `docs/3d/rendering.md`, `docs/3d/cameras.md`, `docs/3d/meshes.md`, `docs/3d/materials.md`, `docs/3d/shaders.md` e `docs/3d/post-processing.md`, a referência `docs/lua-api/graphics3d.md` e as categorias G3D e M3D. Assets e glTF: `haylen::gltf` (`3d/gltf/`, Lua `haylen.gltf`), os formatos de imagem em `graphics::Image`, o tipo de asset em `haylen::assets`, a ferramenta em `engine/tools/model/`, o guia `docs/3d/models.md`, as referências `docs/lua-api/gltf.md` e `docs/lua-api/assets.md` e a categoria MDL. Luz, sombras e ambiente: `haylen::lighting3d` (`3d/lighting/`, Lua `haylen.lighting3d`), os guias `docs/3d/lighting.md` e `docs/3d/environment.md`, a referência `docs/lua-api/lighting3d.md` e a categoria L3D. Cena e nós: `haylen::nodes3d` (`3d/nodes/`, Lua `haylen.nodes3d`), o guia `docs/3d/nodes.md`, a referência `docs/lua-api/nodes3d.md` e a categoria N3D. Animação: `haylen::animation3d` (`3d/animation/`, Lua `haylen.animation3d`) e o contexto comum `haylen::animation` (`engine/src/animation/`), o guia `docs/3d/animation.md`, a referência `docs/lua-api/animation3d.md` e a categoria A3D. Física: `haylen::physics3d` (`3d/physics/`, Lua `haylen.physics3d`), o guia `docs/3d/physics.md`, a referência `docs/lua-api/physics3d.md` e a categoria P3D. Navegação, consultas espaciais e sentidos de IA: `haylen::navigation3d` e `haylen::spatial3d` (`3d/navigation/` e `3d/spatial/`), os guias `docs/3d/navigation.md` e `docs/3d/spatial.md`, as referências `docs/lua-api/navigation3d.md` e `docs/lua-api/spatial3d.md` e a categoria NAV. Áudio 3D: `haylen::audio` (`engine/src/audio/`, Lua `haylen.audio` em `engine/lua/src/audio/`), o guia `docs/audio/spatial.md`, a referência `docs/lua-api/audio.md` e a categoria S3D. Partículas e efeitos: `haylen::particles3d` (`3d/particles/`, com os rastros), `haylen::terrain3d` (`3d/terrain/`, com o terreno, a água e a vegetação), `haylen::procedural3d` (`3d/procedural/`) e os splats, as nuvens de pontos e os volumes em `haylen::graphics3d`, os guias `docs/3d/particles.md`, `docs/3d/terrain.md` e `docs/3d/procedural.md`, as referências de cada módulo, a categoria E3D dos efeitos e a categoria TER do terreno, da água, da vegetação e do resto do mundo ao ar livre. XR: `haylen::xr` (`engine/include/haylen/xr/` e `engine/src/xr/`, os hosts em `engine/src/platform/<plataforma>/xr/`, Lua `haylen.xr` em `engine/lua/src/xr/`, testes em `engine/tests/xr/` e `engine/lua/tests/xr/`), os guias de `docs/xr/`, a referência `docs/lua-api/xr.md` e a categoria XRS. Extensibilidade: o guia `docs/core/extending.md` e a categoria `plugins` (PLG). O ponto de extensão de cada seção é o que o item de extensões em C++ por subsistema nomeia, e o binding Lua de cada seção segue o item da API Lua do 3D.

Regras que valem para todo item: todo item de capacidade tem pelo menos um teste com código no projeto de testes, na categoria da sua seção acima, mesmo quando a sua lista de testes não diz "projeto de testes", e o código entra em `samples/tests/README.md` na mesma mudança. Um recurso que o item marca como do nível moderno tem no nível portátil (WebGL2, OpenGL ES 3.0 e as GPUs da classe do Adreno 610 no perfil de celular) a alternativa que o item nomeia, informada como `fallback` em `graphics3d.capabilities()`, ou responde `unsupported` com o motivo, e um item que não nomeia a alternativa não está pronto. Uma lacuna de plataforma ou de API gráfica é dita no item e na tabela de `docs/graphics/rhi.md` ou de `docs/tools/distribution.md` com o motivo, como impossibilidade da plataforma, nunca como trabalho que falta. O orçamento de desempenho de cada item é a taxa da tela (60 quadros por segundo) com o perfil de celular da seção `rendering` na cena de referência da sua categoria no moto g8 plus (Adreno 610) e no Apple TV 4K de primeira geração, medida com o tempo de GPU da engine, e um item que não cabe baixa a sua qualidade pelo perfil, nunca a taxa. Um quadro que desenha o que o anterior desenhou não aloca no subsistema do item (teste com `test::AllocationTracker`), o trabalho pesado (leitura, decodificação, assados, cozimento de malhas, montagem de listas e simulações em lote) roda no `core::JobSystem` ou na GPU e nunca segura a thread do quadro, e nenhuma API chama Lua por objeto num caminho quente. Cada fase confere, com os seus assets, a pausa e a retomada, a perda do dispositivo de GPU e a recarga no desenvolvimento. Um item que muda código 2D existente (mudanças no `gpu::Device`, o formato dos pacotes de shader, o grafo de render, o mixer e os nós) diz o que muda no 2D e prova que nada mudou sem pedido: os testes 2D, as referências de GPU 2D, as capturas antes e depois das categorias 2D que a mudança toca no WebGPU e no WebGL2, olhadas de perto, o quadro 2D sem alocação e o `haylen engine bench` 2D sem regressão.

Ordem do trabalho e dependências entre as fases: primeiro a estabilização do que já existe (os itens abertos de correção, de revisão e de desempenho), enquanto as fundações que são só adições, como a matemática 3D, já correm. Depois vêm a fase de RHI e grafo de render, que leva também o cache persistente de pipelines, o compilador de shaders, o renderizador 3D, os assets e o glTF, os materiais, a luz e o resto, na ordem das seções abaixo. Um item depende só de itens das fases anteriores, com estas exceções, ditas também no próprio item: o teste de GPU do núcleo do renderizador com cubo e esfera iluminados entra com o material PBR padrão e a luz direcional. O leitor do glTF e os testes de CPU do núcleo inteiro e de todas as extensões entram na fase de assets, enquanto o teste de GPU e o comportamento de cada extensão entram com o subsistema que a usa (os materiais, as luzes, a animação, os nós, a física e os splats), e o item de conformidade fecha depois de todos eles, de modo que nenhuma parte do glTF fica fora do 3D. Os plugins internos do 3D entram cada um com o seu subsistema. Os mecanismos comuns de extensão (a contribuição `enginePlugin`, os tipos de asset em Lua e os registros que as partes embutidas usam) entram antes do primeiro subsistema 3D, para que cada subsistema nasça com o seu ponto de extensão.

#### Acceptance criteria

- [ ] Todos os cartões deste épico estão em done, com a revisão final do grupo feita item por item.

#### Attachments

- None

### KB-032

- **Title:** Convenções 3D fixas em toda a engine
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Finished:** 2026-11-26
- **Progress:** No `main` em `80ed50923`. A gravidade padrão tem um dono só, `math::Math::kStandardGravity`, com `m.standardGravity` no Lua. Entram também o raio de picking `Ray3D::fromView`, a tabela de unidades em `docs/3d/coordinates.md` e o teste da matriz espelhada. O resto das convenções e da matemática do 3D já existia, com testes e documentação. A verificação passou na nuvem: o `haylen test` do Linux com o GCC e avisos como erros, o formato e o pytest. Os gamepads da Apple leem a constante comum desde `11e3e6ddb`. Falta a execução completa da CI.
  - `Vec3`, `Vec4`, `Mat3` e `Mat4`;
  - `Quat`, com `slerp` e `nlerp`, e `DualQuat`;
  - `Plane`, `Sphere`, `Ray3D`, `Frustum` e `Transform3D`;
  - `Box`, `Obb`, `Capsule` e `Triangle`;
  - as projeções com profundidade invertida e `math::Mat4::DepthRange`.

Nenhuma conversão de convenção fica fora do seu dono. Faltam quatro coisas:
  - o raio de picking a partir da visão, `Ray3D::fromView`, com o plano distante no infinito;
  - a tabela de unidades em `docs/3d/coordinates.md`, com a gravidade de 9,81 m/s²;
  - um teste de que uma matriz espelhada inverte a ordem dos vértices;
  - a gravidade padrão num lugar só, porque hoje ela se repete em três lugares da engine.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Fundações.

Convenções 3D fixas em toda a engine: mão direita, eixo Y para cima, a câmera olha para −Z, 1 unidade é 1 metro em física, áudio, XR e luz, e toda distância, tamanho e posição da API 3D está em metros e toda velocidade em metros por segundo (perto e longe das câmeras, alcances de luzes, distâncias de sombras, de neblina, de LOD, de culling e de fade, atenuação e Doppler do áudio, raio e altura de agentes, tamanho de células de navegação, ondas de água, terreno, decalques, partículas, larguras de linhas em metros e os espaços de referência de XR), a massa em quilogramas, a força em newtons, o torque em newton-metros, a densidade em quilogramas por metro cúbico, a gravidade padrão de 9,81 m/s² para −Y, e só a lente e o sensor da câmera física em milímetros, como a fotografia mede, com o glTF lido sem escala porque também mede em metros e os outros formatos levados a metros pela importação, enquanto o 2D guarda as suas unidades (os pixels e os pixels por metro da física 2D), ângulos em radianos como no 2D, matrizes em coluna maior multiplicadas como `projection * view * model`, quaternions `(x, y, z, w)` normalizados, triângulos de frente no sentido anti-horário, profundidade reversa com profundidade em float onde a API permite, o intervalo de profundidade de cada API isolado no `gpu::Device` (0 a 1 em Metal, Direct3D, Vulkan e WebGPU, −1 a 1 no OpenGL e no WebGL2 corrigido na projeção, com `glClipControl` onde existe), a origem de texturas e de render targets igual em todas as APIs, luz em espaço linear, cor base e emissiva em sRGB, normal e ORM lineares e tone mapping só no fim. Existe: as convenções estão nas regras de arquitetura do `AGENTS.md` e em `docs/3d/coordinates.md` com desenhos e exemplos, e os eixos são código em `Vec3::right`, `up` e `forward` com teste da mão direita. Falta: o intervalo de profundidade de cada API no `gpu::Device` com os testes de GPU de profundidade, picking e escala negativa, que ficam com a RHI, e o `docs/3d/coordinates.md` com a unidade de cada grandeza (massa, força, torque, densidade, velocidade, gravidade e lente), que o `AGENTS.md` já diz. Testes: CPU de cada convenção (projeção e desprojeção dentro de um limite, perto e longe com profundidade reversa, sRGB ida e volta sem gama dobrada), GPU de profundidade e de picking iguais em todas as APIs e de escala negativa com a face certa. Pronto quando nenhum módulo 3D tiver uma conversão de convenção fora do lugar dela.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] Pronto quando nenhum módulo 3D tiver uma conversão de convenção fora do lugar dela.
- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-033

- **Title:** Mundos grandes
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Fundações.

Mundos grandes: posições de mundo guardadas com precisão suficiente e o deslocamento da origem em `nodes3d::NodeTree`, que recentraliza o mundo quando a câmera passa de um limite e avisa física, áudio, partículas, navegação e XR na mesma passada, com renderização relativa à câmera para que objetos longe da origem não tremam. Testes: CPU com coordenadas na casa dos milhões de metros (sem tremor no que se desenha, física e consultas iguais antes e depois do deslocamento), GPU de uma cena longe da origem, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-034

- **Title:** Matemática em lote e SIMD
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-24
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Matemática em lote sem chamada por item, para quem transforma ou testa muitos objetos de uma vez. O `math::MatrixBatch` multiplica um pai por cada matriz de um array (`multiply`), multiplica pares (`multiplyPairs`) e aplica uma matriz a pontos (`transformPoints`), e o `Frustum::cull(boxes, visible, tolerance)` escreve os índices das caixas visíveis. Os laços rodam em lanes de 4 floats com SSE2, Neon ou o SIMD do WebAssembly, com um caminho escalar de referência que os testes comparam. Em Lua: `m.matrixBatch` e `frustum:cull(boxes)`. Medido com `haylen engine bench --suite algorithms` num Mac Apple silicon com 100 mil itens: pai vezes cada matriz de 0,42 ms para 0,22 ms e culling de caixas de 1,14 ms para 0,55 ms. Aplicar uma matriz a pontos fica igual, porque o laço é limitado pela memória. A montagem dos dados de instância do renderizador em lote é o cartão KB-292.

#### Acceptance criteria

- [x] `BatchMathTest` confere o caminho SIMD e o escalar contra `Mat4` e `Frustum::classify`, e os testes Lua de `MatrixLuaTests` e `Geometry3DLuaTests` cobrem a API Lua (commit `981f7881c`).
- [x] Os caminhos SSE2, Neon de armv7 e WebAssembly compilam sem aviso, e o SDK web compila com `-msimd128`.
- [x] O caso do benchmark de algoritmos mede os dois caminhos.

#### Attachments

- [Referência de `haylen.math`](docs/lua-api/math.md)
- [Matemática](docs/core/math.md)
- [Build](docs/tools/build.md)

### KB-035

- **Title:** Plugins internos do 3D em engine/src/plugins/ pelo mesmo contrato plugins::Plugin que o 2D usa
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Fundações.

Plugins internos do 3D em `engine/src/plugins/` pelo mesmo contrato `plugins::Plugin` que o 2D usa: `Graphics3DPlugin` (cujos módulos Lua `haylen.graphics3d` e `haylen.lighting3d` são `lua::modules::Graphics3DModule` e `Lighting3DModule` da camada Lua, registrados em `lua::modules::BuiltInModules`, porque nenhum plugin de engine instala Lua), `Nodes3DPlugin`, `Animation3DPlugin`, `Physics3DPlugin`, `Navigation3DPlugin`, `Particles3DPlugin`, `Spatial3DPlugin`, `Procedural3DPlugin`, `Terrain3DPlugin`, `GltfPlugin` e `XrPlugin`, registrados por `plugins::BuiltInPlugins` na ordem das dependências e usando `fixedUpdate` para a física, `update` para animação e nós, `render` para as visões 3D, `renderOverlay` para desenhos de depuração e `isFrameComplete` para segurar a tela de abertura até o primeiro mundo 3D carregar com todas as texturas, cada plugin entrando com o seu subsistema. Testes: CPU da ordem de registro e de cada gancho, Lua de `require` de cada módulo.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-036

- **Title:** Ordem do quadro com 3D, escrita em docs/core/architecture.md
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Fundações.

Ordem do quadro com 3D, escrita em `docs/core/architecture.md`: eventos e entrada, `update` do app, animação 3D, transformações dos nós em paralelo no `core::JobSystem`, sincronização com a física no passo fixo e interpolação para o desenho, preparação da renderização (culling, LOD, listas de desenho e dados de instância) em jobs sem Lua, montagem do grafo de render do quadro (sombras, visões 3D, canvases 2D, UI, sobreposições, saídas e visões de XR), execução e apresentação. Teste NullDevice que grava a sequência de um quadro com 3D, 2D e UI e confere a ordem.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-037

- **Title:** Handles e threads de todo objeto 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Fundações.

Handles e threads de todo objeto 3D: handles com geração (nós, malhas, materiais, luzes, corpos, agentes, emissores, sessões de XR), que falham com uma frase clara depois de destruídos, userdata Lua que falham do mesmo jeito, mutação de cena ou criação de recurso de GPU fora da thread do quadro recusada com erro explícito, e tudo o que uma cena ou outro dono cria terminando com ele pelos donos de `lua::Owners`. Os handles ficam no núcleo, e os userdata e os donos ficam na camada Lua, nas pastas `engine/lua/src/3d/<contexto>/`, com os testes de Lua em `engine/lua/tests/3d/<contexto>/`. Testes: CPU de handle velho num espaço reaproveitado, de mutação vinda de um worker, Lua de `pcall` num nó destruído e de limpeza por dono.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-038

- **Title:** Dados em lote entre Lua e C++ sem chamada por objeto
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Fundações.

Dados em lote entre Lua e C++ sem chamada por objeto: transformações, cores e dados de instâncias, ossos, pontos e partículas passam por buffers de float compartilhados com o data view do Varn (o módulo `dataview` em Lua e `varn::dataview::DataView` em C++), com funções em lote com os nomes do 2D (`tree:writeTransforms(nodes, view)` e `tree:readTransforms(nodes, view)`, como no `nodes2d`, e `instances:write(view, first, count)`) e sem cópia onde é seguro. Os buffers e as funções em lote ficam no núcleo, e as funções em Lua ficam nos bindings de `engine/lua/src/3d/<contexto>/`, com os testes de Lua em `engine/lua/tests/3d/<contexto>/`. Testes: Lua que move 100 mil nós num quadro sem um laço de chamadas por nó, CPU sem alocação no caminho, benchmark Lua no `haylen engine bench`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-039

- **Title:** A API Lua do 3D como uma API só, com as palavras do 2D e de docs/tools/api-policy.md
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Fundações.

A API Lua do 3D como uma API só, com as palavras do 2D e de `docs/tools/api-policy.md`: os módulos `haylen.<contexto>3d`, mais `haylen.gltf` e `haylen.xr`; os objetos nascem de funções `new<Tipo>` do módulo (`graphics3d.newScene`, `newCamera`, `newMesh`, `newMaterial`, `newBatch`, `newMaterialGraph` e `newCameraControl(kind, camera, options)`, como `audio.newEffect(kind, options)`; `lighting3d.newLight({type = 'point'})` com a chave `type` de `lighting2d.newLight`, `newEnvironment`, `newReflectionProbe` e `newProbeGrid`; `nodes3d.newTree()`; `animation3d.newAnimator`; `physics3d.newWorld(options)` com `world:createBody({type = 'dynamic'})` e `world:createJoint` como no `physics2d`; `navigation3d.newNavMesh`, `newCrowd`, `newAgent` e `newGraph`; `particles3d.newEmitter(options)` ou `(effect, overrides)`, `newSystem` e `newTrail` como no `particles2d`; `spatial3d.newBvh`, `newAabbTree`, `newOctree`, `newHashGrid` e `newKdTree`; `terrain3d.newTerrain`, `newWater` e `newFoliage`), os valores de matemática nascem das funções minúsculas de `haylen.math` (`m.vec3`, `m.quat`, `m.transform3d`, `m.spline3d`, pela regra de nomes do `AGENTS.md`), os objetos que existem como nós são também componentes de `nodes3d` com os mesmos nomes de opções, as opções vão numa tabela no fim com chaves camelCase e a chave desconhecida recusada com `Unknown option "<key>".`, os enums são strings camelCase da tabela única de cada enum, os getters e setters viram propriedades sem prefixo (`camera.fov`, `light.intensity`), os eventos seguem o módulo 2D irmão, os da física como propriedades de callback (`world.onContactBegin`, `onContactEnd`, `onHit`, `onSensorBegin`, `onSensorEnd` e `onJointBreak`, como no `physics2d`) e os outros com `object:on(event, listener, {owner = scene})` e `object:emit(name, ...)`, como `haylen.events` e `node:on` do `nodes2d`, os eventos do vocabulário do ciclo de vida têm nomes camelCase terminados em `Changed` (`thermalStateChanged`, `xrSessionStateChanged`), toda função que registra callback, tarefa ou job leva `owner`, toda leitura lenta tem a versão `...Async` que devolve uma promise, e os dados em lote passam por data views com `write...` e `read...` como `tree:writeTransforms`. Cada item que acrescenta um nome confere este item. Testes: Lua de cada regra em cada módulo (opção desconhecida, enum fora da tabela, `owner` que termina o que registrou), e o teste de repositório novo `tools/tests/repository/test_lua_names.py`, que lê as páginas de `docs/lua-api/` do 2D e do 3D e falha num nome de função, opção, enum ou evento fora destas regras.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-040

- **Title:** Níveis de qualidade e capacidades do renderizador 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Fundações.

Níveis de qualidade e capacidades do renderizador 3D: `graphics3d.capabilities()` devolve o nível (portátil ou moderno) e cada recurso com o estado `supported`, `fallback` ou `unsupported` e o motivo, a alternativa de cada recurso é explícita, registrada uma vez no log e listada em `graphics3d.stats().degradedFeatures`, e nenhum recurso diz `supported` sem teste de GPU na API. Testes: NullDevice com capacidades simuladas de cada API, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-041

- **Title:** Seções novas do haylen.json, validadas pelo esquema com erros claros e lidas antes de qualquer Lua
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Fundações.

Seções novas do `haylen.json`, validadas pelo esquema com erros claros e lidas antes de qualquer Lua: `rendering` (qualidade padrão, sombras, antisserrilhado, tone mapping, saída HDR, escala de resolução e orçamentos de luzes), `textures` (perfis de compressão por caminho e plataforma), `models` (perfis de importação e de preparação dos modelos por caminho), `physics3d` (passo fixo, gravidade, nomes das camadas de colisão e limites de corpos e contatos), `xr` (modos, recursos exigidos e opcionais, espaço de referência e taxa de quadros) e `modules`, a lista dos módulos que o app liga pela decisão de módulos. Testes: pytest do esquema e da resolução, CPU da leitura e dos erros, `haylen project inspect` mostrando cada valor com a origem.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-042

- **Title:** Mouse relativo para câmeras em primeira pessoa e de voo, sobre o window.setMouseMode('locked') e o input.mouseDelta()…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Fundações.

Mouse relativo para câmeras em primeira pessoa e de voo, sobre o `window.setMouseMode('locked')` e o `input.mouseDelta()` que já existem: o movimento cru do mouse, sem a aceleração do sistema e em contagens do aparelho em vez de unidades de design, por `input.mouseDelta({raw = true})` onde a plataforma dá (o modo relativo do SDL com o movimento cru nos desktops e o `unadjustedMovement` do Pointer Lock da web, com a resposta `unsupported` e o motivo no navegador que não o tem), e o travamento onde hoje falta, pelas APIs das plataformas: a captura de ponteiro do Android (`View.requestPointerCapture`, para mouses em tablets, Chromebooks e modos de desktop) no lugar da recusa de hoje, e o `prefersPointerLocked` do UIKit no iPadOS com mouse, que o sistema concede só a uma cena em tela cheia, com a resposta `unsupported` e o motivo em celulares sem mouse e na TV. Testes: CPU com o host headless, Lua, projeto de testes na categoria de entrada, e as referências `docs/lua-api/window.md` e `docs/lua-api/input.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

Depende do KB-293, que dá o modo do mouse da janela.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-043

- **Title:** Acessibilidade no 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Fundações.

Acessibilidade no 3D: o movimento reduzido do sistema desliga ou reduz tremor de câmera, balanço da cabeça, desfoque de movimento e flashes, o contraste alto e a escala de texto valem nas GUIs no mundo e no texto 3D, a visão de daltonismo vale nas visões 3D, e as GUIs no mundo entram na árvore de acessibilidade. Testes: CPU com as configurações simuladas, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-044

- **Title:** Estado térmico e de desempenho do sistema em platform::System e haylen.system…
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-24
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

O estado térmico do aparelho chega ao app: `platform::ThermalState` (`unknown`, `nominal`, `fair`, `serious`, `critical`) em `System::getThermalState`, o evento `thermalStateChanged` com `{state}` no vocabulário do ciclo de vida e `system.thermalState()` em Lua. A Apple lê o `NSProcessInfo.thermalState` e a sua notificação, o Android lê o `PowerManager` a partir da API 29, e o Windows, o Linux e a web respondem `unknown`, com o motivo na documentação.

#### Acceptance criteria

- [x] `SystemTest.PublishesEveryChangeOfTheThermalStateOnce`, `AndroidThermalStatusTest` e `SystemLuaTest` passam, e o PLT-004 do projeto de testes mostra o estado (commit `f2ae693f2`).
- [x] O SDK web e o SDK Android de arm64-v8a compilam. Windows e Linux são provados pela próxima execução completa da CI.

#### Attachments

- [Ciclo de vida](docs/core/lifecycle.md)
- [Referência de `haylen.system`](docs/lua-api/system.md)
- [Eventos](docs/lua-api/events.md)

### KB-045

- **Title:** Usos de buffer separados do modo de atualização em gpu::Device (engine/include/haylen/gpu/Device.hpp)
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-26
- **Progress:** No `main` (`1fa30caea`): os buffers ganham usos e três modos de atualização (imutável, dinâmico e stream), `copyBuffer`, `readBuffer` e uniform buffers ligados por faixa com alinhamento de 256, com as regras em `BufferRules` para todo dispositivo e o dispositivo nulo, `graphics::Buffer` e `graphics.newBuffer` em Lua. O OpenGL passou a usar blocos std140, o compilador de shaders foi para o formato 4 e todos os pacotes `.shader` foram compilados de novo. Passaram o Mac, o Linux com clang e GCC, Vulkan, OpenGL, OpenGL ES, WebGPU, WebGL2 e o emulador Android. O Direct3D 11 e 12 ainda não foram compilados num Windows, e a próxima execução completa dá essa prova.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Usos de buffer separados do modo de atualização em `gpu::Device` (`engine/include/haylen/gpu/Device.hpp`): vértice, índice, uniform, storage, indireto, origem e destino de cópia, com atualização por faixa, e `graphics::Buffer` público para apps e plugins (criar, atualizar faixas e ler de volta de forma assíncrona). Toda mudança no `gpu::Device` leva junto todos os dispositivos, o `gpu::NullDevice` (que confere usos e faixas) e o dispositivo do port de teste, e sobe `port::Contract::kVersion` com `docs/platform/ports.md`. Testes: NullDevice de usos inválidos e faixas fora do buffer, GPU de cada uso em todas as APIs, Lua de `graphics.newBuffer`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-046

- **Title:** Compute no gpu::Device
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Compute no `gpu::Device`: programas de compute, `dispatch` direto e indireto, buffers e texturas de storage, atômicos e os grupos de trabalho refletidos do pacote de shader, em Metal, Direct3D 12, Direct3D 11, Vulkan, OpenGL 4.3, OpenGL ES 3.1 ou mais novo, WebGPU e no dispositivo de um port que declare, e `unsupported` com motivo em WebGL2 e OpenGL ES 3.0, sem emular. Em `graphics` e Lua, `graphics.newComputeProgram` e `graphics.dispatch` para apps e plugins, com a alternativa de cada recurso da engine que usa compute documentada. Testes: NullDevice de ordem e hazards, GPU de escrita em storage seguida de leitura em todas as APIs que têm compute e de recusa nas que não têm, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-047

- **Title:** Simulação por texturas no nível portátil
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Simulação por texturas no nível portátil: `graphics::TextureSimulation` (Lua `graphics.newTextureSimulation`) guarda estados em texturas float de ida e volta, atualizados por programas de fragmento que leem os estados do passo anterior, com vários estados que se leem entre si e a leitura dos estados no shader de vértice para desenhar pontos e malhas, para que partículas, tecido, ondas e fluidos 2D simulem na GPU também no WebGL2 e no OpenGL ES 3.0, que não têm compute. A exigência de alvos float renderizáveis (`EXT_color_buffer_float` no WebGL2 e no OpenGL ES) entra nas capacidades, e onde falta a simulação responde `unsupported` com o motivo. Testes: GPU de uma simulação semeada igual dentro da tolerância no WebGL2, no OpenGL ES 3.0 e nas APIs com compute, NullDevice, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-048

- **Title:** Algoritmos de GPU prontos em graphics::GpuAlgorithms, por compute no nível moderno
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Algoritmos de GPU prontos em `graphics::GpuAlgorithms`, por compute no nível moderno: soma de prefixos, redução, compactação, histograma e ordenação radix, bitônica e por contagem sobre buffers de storage, com chaves de 32 bits e valores, usados pelos splats, pelas partículas transparentes, pelo culling na GPU, pela exposição automática e pelos apps. Em Lua, `graphics.sortBuffer`, `graphics.scanBuffer` e `graphics.reduceBuffer` sobre `graphics.Buffer`, e no nível portátil a resposta `unsupported` com o motivo, enquanto os recursos da engine que os usam ordenam em jobs na CPU como alternativa explícita. Testes: GPU contra a referência da CPU em tamanhos 0, 1, um a mais que o grupo de trabalho e 2²⁰ em todas as APIs com compute, Lua, benchmark.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-049

- **Title:** Barreiras e hazards
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Barreiras e hazards: o estado de cada recurso entre passes é conhecido (pelo grafo de render e pelo dispositivo), as transições de Vulkan e Direct3D 12 saem dele, e o `gpu::NullDevice` detecta leitura depois de escrita sem transição, escrita sobre escrita, amostrar um anexo que o pass escreve e acesso fora dos limites. Testes: NullDevice de cada hazard com a mensagem que nomeia o pass e o recurso, GPU sem mensagens das camadas de validação de Vulkan, Direct3D 12 e Metal.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-050

- **Title:** Draws indiretos
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Draws indiretos: `drawIndirect` e `drawIndexedIndirect`, vários draws por chamada e contagem vinda da GPU onde a API tem, com o caminho de draws preparados na CPU como alternativa explícita e a métrica de draw calls. Junto vêm os pacotes de comandos gravados uma vez e repetidos a cada quadro para as partes estáticas (os pacotes de render do WebGPU, os buffers de comandos indiretos do Metal, os pacotes do Direct3D 12 e os buffers secundários do Vulkan), regravados só quando algo da parte muda, com a gravação comum como alternativa explícita nas APIs sem eles. Testes: GPU do resultado igual ao da CPU em todas as APIs e de um pacote repetido igual ao desenho comum, NullDevice.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-051

- **Title:** Tipos de textura até graphics
- **Status:** testing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Progress:** No `main` (`295bca12a`): arrays de cubo com `textureCubeArray` na linguagem e o pacote de shader no formato 5, views de imagem com os limites do Direct3D, mipmaps gerados na GPU (nativos no Metal, Vulkan, OpenGL e Direct3D 11, e um programa do próprio dispositivo no Direct3D 12 e no WebGPU), escrita por mip e camada, profundidade e resolve num mip e numa camada, e `kind`, `layers`, `depth` e `texture:view` em Lua. No OpenGL ES, só os programas com array de cubo saem como 3.2, e o WebGL2 recusa. Passaram o Mac (3285 testes e Metal), o Linux com clang e GCC, Vulkan, OpenGL, WebGPU e WebGL2, o emulador Android (228 testes) e o Windows com o MSVC (3284 testes e 127 testes de GPU no Direct3D 11 e 12 na MX110, na Intel e no WARP). O commit fixa o compilador de shaders `1cb6772` com o formato 5 e leva o contrato de ports 18, e com o compilador fixado passaram o Mac (3329 testes e Metal) e o Linux com clang e Vulkan. A próxima execução completa do `main` dá a prova de todas as plataformas.

A execução completa 45888323959 achou um defeito do tradutor de OpenGL ES do emulador Android sobre o SwiftShader 4: um passo só de profundidade numa camada depois da primeira cai em outra camada, em todos os formatos de profundidade. O `a7ea2fa5e` traz a capacidade `depthLayers`, falsa só nesse tradutor por uma entrada da tabela de defeitos de driver, com a recusa, o teste que é pulado com a frase da capacidade e um teste do dispositivo nulo, e passou na imagem do emulador da CI: o teste filtrado e toda a suíte de GPU do Android (230 testes). A próxima execução completa do `main` dá a prova final.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Tipos de textura até `graphics`: cubemap, array de cubemaps (onde a API tem, e no WebGL2 e no OpenGL ES 3.0, que não têm, `unsupported` com o motivo, enquanto as sondas da engine usam um atlas de faces), array 2D e textura 3D expostos em `graphics::Texture` (hoje só 2D), com envio por camada, face e mip, geração de mips na GPU, e visões de uma face, camada ou mip como anexo e como amostra. Em Lua, a forma de hoje com o tipo nas opções: `graphics.newTexture(width, height, {kind = 'cube' | 'array' | 'volume', layers = 6, depth = 1})`. Testes: GPU de cada tipo em todas as APIs (incluindo amostrar mip e camada certos e resolver sem feedback), NullDevice, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-052

- **Title:** Formatos de pixel novos com tabelas de capacidade por API (filtrável, renderizável, mesclável e de storage)
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-26
- **Progress:** No `main` (`0b278a7fc`): os formatos BC, ETC2, EAC, ASTC e os de ponto flutuante compactado, com uma tabela de suporte por formato em todo dispositivo de GPU, lida em `Capabilities::formats`. Passaram os testes de GPU do Metal no Mac, de Vulkan e OpenGL no Linux, de WebGPU e WebGL2 na web e do emulador Android. A próxima execução completa dá a prova do Direct3D no Windows.

A execução completa 45824669078 no `main` (`fefb03df5`) passou nos testes do Windows com o Direct3D, nos da web e nos da Apple, e o emulador Android já tinha passado no gate do cartão.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Formatos de pixel novos com tabelas de capacidade por API (filtrável, renderizável, mesclável e de storage): R16F, RG16F, RGBA16F, R32F, RG32F, RGBA32F, R11G11B10F, RGB10A2, RGBA8 sRGB, profundidade amostrável com comparação, e os comprimidos BC1 a BC7, ETC2 e EAC, e ASTC de 4x4 a 12x12 (HDR onde existe), detectados em tempo de execução, enviados nativos quando há suporte e com a alternativa explícita e registrada quando não há. Testes: GPU de envio e amostragem de cada formato em todas as APIs que o têm, NullDevice de formato não suportado.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-053

- **Title:** Samplers completos
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Finished:** 2026-11-26
- **Progress:** No `main` (`ac6de4fb7`): as cores de borda, o viés do nível de detalhe e os limites de anisotropia nos samplers de todo dispositivo de GPU e nas texturas. Os testes pulam o viés onde a API não o tem, no Metal e no WebGPU, e a cor de borda no WebGPU. Passaram os testes de GPU do Metal, de Vulkan e OpenGL no Linux, da web e do emulador Android. A próxima execução completa dá a prova do Direct3D no Windows.

A execução completa 45824669078 no `main` (`fefb03df5`) passou nos testes do Windows com o Direct3D, nos da web e nos da Apple, e o emulador Android já tinha passado no gate do cartão.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Samplers completos: comparação de profundidade para sombras, anisotropia até o limite do aparelho, viés e limites de LOD, repetição por eixo U, V e W, e cor de borda só onde todas as APIs da plataforma têm, com a lacuna documentada. Testes: GPU de comparação e anisotropia, NullDevice.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-054

- **Title:** Renderização em várias camadas num pass (multiview)
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Renderização em várias camadas num pass (multiview): Vulkan multiview, amplificação de vértices do Metal, instanciação de visões do Direct3D 12, `OVR_multiview` no OpenGL e `OVR_multiview2` no WebGL2 onde existem, com o índice da visão no shader, e dois passes como alternativa explícita, usado pelo estéreo de XR e pelos cubemaps de sombras e sondas. Testes: GPU das duas visões iguais à referência em todas as APIs (multiview ou dois passes), NullDevice.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-055

- **Title:** Render targets completos em graphics::RenderTarget (hoje só cor)
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-27
- **Progress:** Pronto na `main` (`826ace4bb` e `01d844af1`, contrato de port 20): render targets com até quatro cores, profundidade, amostras, resolve de profundidade e anexos sem memória em todo dispositivo de GPU, no graphics e no Lua. Passou no Mac (Metal e o simulador do iOS), no Linux (clang, GCC, Vulkan, OpenGL, WebGPU, WebGL2, SDK web e o emulador Android) e no Windows (MSVC no notebook, e na VM com GPU AMD da Azure: Direct3D 11 e 12, Vulkan, OpenGL e WARP, de 176 a 177 testes cada, sem falha). O `GpuSurfaceTest.ReadsTheInputOfAFrameBehindOneFrameAtMost` passou na sessão de desktop em todas as APIs.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Render targets completos em `graphics::RenderTarget` (hoje só cor): anexos de profundidade e stencil, vários anexos de cor, MSAA com resolução de cor e de profundidade onde existe, formatos HDR, alpha para cobertura e escolha de carregar, limpar ou descartar cada anexo, com anexos sem memória nos GPUs de tiles da Apple quando o conteúdo não sai do pass. Testes: GPU de MSAA 2x, 4x e 8x conforme a capacidade, de profundidade e de vários anexos em todas as APIs, NullDevice, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-056

- **Title:** Consultas de GPU
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Consultas de GPU: tempo por pass (hoje só o quadro inteiro) e consultas de oclusão onde a API tem, com o resultado lido sem esperar e "indisponível" explícito onde não há. Testes: GPU de tempos positivos ou indisponíveis em todas as APIs, NullDevice.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-057

- **Title:** Formatos de vértice e topologias para 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Formatos de vértice e topologias para 3D: índices de juntas inteiros de 8 e 16 bits, meio float, normais e tangentes empacotadas (10-10-10-2 e octaédricas), taxa por instância, e pontos, linhas, faixas de linhas e faixas de triângulos em todas as APIs, com os limites de tamanho de ponto documentados. Testes: GPU de cada formato e topologia, NullDevice de layout inválido.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-058

- **Title:** Texturas externas para XR
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Texturas externas para XR: o `gpu::Device` embrulha sem posse as imagens do compositor de cada runtime (as texturas Metal dos Compositor Services do visionOS, as imagens Vulkan, Direct3D 11, Direct3D 12 e OpenGL das swapchains do OpenXR, o framebuffer da camada WebXR no WebGL2 e a ligação WebGPU de XR onde o navegador oferece), com aquisição, sincronização e liberação por runtime. Testes: GPU com imagens externas simuladas em cada API (renderizar, liberar, nada retido depois das cercas), NullDevice.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-059

- **Title:** Cache de pipelines
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Cache de pipelines: chave estável a partir do programa, do layout, da mistura, da profundidade, do recorte e dos formatos dos alvos, preparação no pool de I/O pelo `gpu::Device::prepareProgram` também para os programas 3D, e cache persistente entre execuções para o 2D e o 3D, para que a partida de um app, como a do Vulkan no Adreno 610, não compile os seus pipelines: o cache de pipelines do Vulkan, os arquivos binários do Metal, a biblioteca de PSOs do Direct3D 12 e os binários de programa do OpenGL e do OpenGL ES onde o driver os dá, guardados na pasta de cache do app, lidos como entrada não confiável, recusados e refeitos quando o driver, o aparelho ou a engine mudam, e nenhum na web, onde o navegador guarda os seus, nenhuma compilação no meio de um quadro quente e `graphics3d.prepare(materials)` para aquecer antes de uma cena. Testes: GPU com 1000 pipelines sem compilar durante um quadro, CPU da chave, benchmark de tempo de primeiro quadro.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-060

- **Title:** Envio e memória de GPU para 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Envio e memória de GPU para 3D: anel de staging com orçamento por quadro, pool de geometria com subalocação, contas de memória por categoria (texturas, malhas, alvos e buffers) em `debug.stats()`, leitura assíncrona de alvos HDR sem esperar no quadro, e reconstrução dos recursos 3D a partir dos assets depois de perder o dispositivo (dispositivo perdido no WebGPU, contexto perdido no WebGL2 e no OpenGL ES, dispositivo removido no Direct3D e superfície recriada no Android). Testes: GPU de 100 ciclos de criar e destruir sem nada retido, de perda de dispositivo forçada onde a API permite, NullDevice.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-061

- **Title:** Grafo de render em graphics::RenderGraph (engine/include/haylen/graphics/RenderGraph.hpp, comum a 2D, 3D e XR)
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Grafo de render em `graphics::RenderGraph` (`engine/include/haylen/graphics/RenderGraph.hpp`, comum a 2D, 3D e XR): passes declaram o que leem e escrevem, recursos transitórios com aliasing de memória, compilação com ordem topológica, corte de passes sem uso, recusa de ciclos com o caminho do ciclo e de leitura antes de escrita, barreiras e operações de carregar e guardar certas para GPUs de tiles, fusão de passes compatíveis, execução na thread do quadro sem alocação depois do aquecimento e uma descrição só de leitura para o inspetor e para Lua (`graphics.renderGraph()`, com o nome da classe). Testes: NullDevice de ciclo, leitura antes de escrita, aliasing que reduz memória sem corromper e quadro sem alocação, GPU de uma cadeia de passes em todas as APIs.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-062

- **Title:** O renderizador 2D monta seus passes no grafo de render
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

O renderizador 2D monta seus passes no grafo de render: os passes fixos de `graphics2d` (`FrameSubmitter`, alvos fora da tela, luzes, cadeia de pós, vidro, o desfoque progressivo do grupo BG quando já existir, captura e swapchain) entram como passes do `graphics::RenderGraph`, o código dos passes fixos sai e as variantes de shader de hoje ficam. Pronto quando as imagens de referência de GPU 2D não mudarem, as capturas de todas as categorias 2D do projeto de testes antes e depois em WebGPU e WebGL2 forem iguais olhadas de perto, o quadro 2D continuar sem alocação e o `haylen engine bench` não medir regressão.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] Pronto quando as imagens de referência de GPU 2D não mudarem, as capturas de todas as categorias 2D do projeto de testes antes e depois em WebGPU e WebGL2 forem iguais olhadas de perto, o quadro 2D continuar sem alocação e o `haylen engine bench` não medir regressão.
- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-063

- **Title:** Composição de 2D, 3D, UI, saídas e XR no mesmo quadro
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Composição de 2D, 3D, UI, saídas e XR no mesmo quadro: visões 3D ordenadas junto com os canvases 2D, várias `graphics3d::Scene` no mesmo quadro, cada uma com as suas câmeras (um mundo e a sobreposição de uma arma, ou um personagem numa vitrine da UI), render targets 3D usados como textura no 2D (uma TV numa cena 2D, um minimapa), canvases 2D e GUIs em superfícies 3D, máscara de stencil 3D com sobreposição 2D, alpha pré-multiplicado igual entre 3D e HUD 2D, e recusa de feedback (amostrar o alvo que se escreve). Testes: GPU de 3D para alvo para sprite 2D para UI, de máscara de stencil e de mistura em todas as APIs, NullDevice de feedback recusado, projeto de testes na categoria HYB de 2D e 3D juntos.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-064

- **Title:** Marcadores de depuração de GPU por pass e grupo em todas as APIs, com os nomes dos passes do grafo, para que…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

Marcadores de depuração de GPU por pass e grupo em todas as APIs (grupos de depuração do Metal, eventos do PIX, rótulos de depuração do Vulkan, `KHR_debug` no OpenGL e grupos de depuração do WebGPU), com os nomes dos passes do grafo, para que a captura de GPU de `debug.captureGpuAsync` mostre o quadro 3D por partes. Pronto com uma captura de cada API olhada.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-065

- **Title:** A tabela de capacidades por API e plataforma em docs/graphics/rhi.md cobre cada recurso novo e o estado de…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: RHI e grafo de render.

A tabela de capacidades por API e plataforma em `docs/graphics/rhi.md` cobre cada recurso novo (compute, storage, indiretos, formatos, comprimidos, multiview, MSAA de profundidade, consultas e texturas externas) e o estado de cada dispositivo, atualizada na mesma mudança de cada item desta fase.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-066

- **Title:** Estágio de compute no haylen-shaderc
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Compilador de shaders e biblioteca de shaders 3D.

Estágio de compute no `haylen-shaderc` (repositório irmão do compilador, que mantém um commit e a versão 1.0.0 e é refixado na engine): marcas `@cs` e `@compute` para programas de compute ao lado de `@program`, tamanho do grupo de trabalho explícito e refletido, builtins de invocação, memória compartilhada do grupo com barreiras, funções de subgrupo (soma, votação e embaralhamento) onde o alvo tem, com recusa tipada nos que não têm, validação de limites e recusa tipada para alvos sem compute (GLSL ES 300, com o código do erro e a linha), mais mapas de fonte para que as capturas de GPU mostrem o arquivo e a linha do shader. Testes do compilador: compilação para SPIR-V, MSL, HLSL, GLSL 430 e WGSL com o tamanho refletido, recusa no GLSL ES 300.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-067

- **Title:** Buffers e imagens de storage no compilador
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Compilador de shaders e biblioteca de shaders 3D.

Buffers e imagens de storage no compilador: declarações de leitura, escrita e ambos, arrays de tamanho em tempo de execução, atômicos e layout std430, mapeados por alvo (UAVs no HLSL, buffers de dispositivo no MSL, storage no WGSL e SSBOs no GLSL), refletidos separados dos uniforms e das amostras, com diagnóstico de colisão de bindings entre uniform e storage com a linha da fonte. Testes do compilador por alvo, com validação de SPIR-V e de WGSL.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-068

- **Title:** Reflexão 3D no compilador
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Compilador de shaders e biblioteca de shaders 3D.

Reflexão 3D no compilador: atributos de vértice pela semântica (posição, normal, tangente, UV0, UV1, cor, juntas, pesos e dados de instância), membros de blocos com offset, passo de array e de matriz e a ordem das matrizes, visibilidade por estágio como máscara (um recurso compartilhado entre estágios), vários alvos de cor de saída, índice da visão do multiview em todos os alvos e os recursos que o programa exige. Fixtures de empacotamento (matrizes, arrays, structs aninhadas e booleanos) comparadas entre std140, Metal e HLSL. Testes do compilador e da leitura na engine.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-069

- **Title:** Variantes de shader sem explosão
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Compilador de shaders e biblioteca de shaders 3D.

Variantes de shader sem explosão: palavras-chave declaradas na fonte com chave determinística, só as variantes que o conteúdo usa compiladas no build (a ferramenta lista os materiais do app), cache incremental por fonte e por intermediário, programas e recursos iguais guardados uma vez só no pacote pelo hash do código, e constantes de especialização onde o alvo tem. Um material criado em Lua que pede uma variante que o build não compilou falha com a frase que diz como declará-la, nunca cai em outra variante em silêncio. Testes do compilador, CPU da chave, GPU de 1000 materiais num layout sem travar o quadro.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Progress

- A prioridade subiu em 2026-12-04: o `mesh3d.shader` tem 280 variantes, com 7,4 MB no Metal e 21,5 MB em GL e Vulkan, e a transmissão do KB-089 soma 20 variantes, cerca de 1,5 MB nos alvos de GL e Vulkan, que todo app carrega mesmo sem materiais que as usem.

#### Attachments

- None

### KB-070

- **Title:** Formato do pacote .shader com programas de compute, recursos de storage, variantes, recursos exigidos e…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Compilador de shaders e biblioteca de shaders 3D.

Formato do pacote `.shader` com programas de compute, recursos de storage, variantes, recursos exigidos e hashes de fonte e dependências, JSON determinístico, e a engine (`engine/src/graphics/ShaderResource.cpp`) lendo só esse formato com erro claro para outro. Muda junto: o compilador, o pino em `engine/cmake/haylen-shader-compiler.json` com o SHA-256 da release e da fonte, a recompilação de todos os shaders da engine, dos testes e das amostras, e `docs/graphics/shaders.md`, com as referências de GPU 2D e as capturas das categorias SHD, EFX e LIT iguais antes e depois. Testes: bytes determinísticos, leitor com versão inválida dando erro sem travar, pino conferido.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-071

- **Title:** Bibliotecas Metal pré-compiladas também para os programas do renderizador 3D, para que o dispositivo Metal…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Compilador de shaders e biblioteca de shaders 3D.

Bibliotecas Metal pré-compiladas também para os programas do renderizador 3D (como `haylen-metal-libraries.cmake` faz com os do 2D), para que o dispositivo Metal carregue os programas 3D sem compilar e compile só os `.shader` do app, com o alvo MSL do visionOS conferido (se o MSL de iOS serve ou se o compilador precisa de um alvo próprio) e documentado.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-072

- **Title:** Biblioteca de shaders 3D em engine/shaders/include/haylen/3d/
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Compilador de shaders e biblioteca de shaders 3D.

Biblioteca de shaders 3D em `engine/shaders/include/haylen/3d/`: transformações e empacotamento (normais octaédricas), cor (sRGB e os tone mappers), BRDF (GGX, Smith correlacionado por altura, Schlick, Lambert e Burley, compensação de energia de vários espalhamentos), IBL (amostragem de mips filtrados e LUT de BRDF), luzes pontuais e de área (LTC), sombras (PCF, PCSS, VSM, EVSM e cascatas), neblina, consulta de clusters, skinning, morph, instanciação, decalques, ladrilhamento estocástico, marcha de raios sobre campos de distância, a BRDF de cabelo e o contrato de superfície. Os shaders do renderizador 3D ficam em `engine/shaders/3d/` e os do pós em `engine/shaders/post/`. Testes: compilação em todos os alvos, GPU das funções da BRDF contra valores de referência.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-073

- **Title:** Contrato de superfície para shaders 3D de apps e plugins
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Compilador de shaders e biblioteca de shaders 3D.

Contrato de superfície para shaders 3D de apps e plugins: o shader implementa ganchos (`haylen_vertex(inout Vertex)` para deslocar vértices, `haylen_surface(inout Surface)` com cor base, alfa, normal, metálico, rugosidade, oclusão, emissão e os campos das extensões, `haylen_light` opcional para luz própria e `haylen_coverage` para recortes) e mantém a luz, as sombras, a neblina e os passes da engine, que geram de um mesmo shader as variantes de profundidade, sombra, velocidade e de cada pass, para que geometria deslocada ou recortada também faça sombra certa. O shader lê a cor, a profundidade e a normal da cena onde o pass permite, e blocos de parâmetros de cena e de visão. Testes: GPU de um material próprio com deslocamento e recorte projetando sombra certa em todas as APIs, CPU da reflexão, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-074

- **Title:** Grafos de material no compilador
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Compilador de shaders e biblioteca de shaders 3D.

Grafos de material no compilador: `.materialgraph` (JSON com nós tipados e IDs estáveis, escrito por ferramentas e pelo editor web) compilado pelo `haylen-shaderc` no build e pelo servidor de desenvolvimento ao salvar, com inferência de tipos e espaços, dobra de constantes, eliminação de subexpressões e de nós mortos, ordem canônica e geração de um `.shader` que segue o contrato de superfície. O runtime nunca compila. Famílias de nós: constantes, parâmetros, texturas e UV (incluindo triplanar e paralaxe), espaços (mundo, visão e tangente), matemática, ruído, fresnel, desvanecer por profundidade, cor e profundidade da cena, tempo, deslocamento de vértices, subgrafos, funções próprias tipadas, osciladores, rotação e escala de UV, quadros de folha de sprites, mapeamento equirretangular e de matcap, xadrez, voronoi, ruído curl, desfoques, mistura por altura, ladrilhamento estocástico contra repetição, marcha de raios sobre campos de distância com a profundidade escrita, e as saídas PBR, toon, sem luz, de cabelo, de pós, de céu, de neblina volumétrica e de partículas. Testes do compilador: ciclo e tipo errado com o ID do nó, dobra igual ao original dentro do epsilon, saída PBR do grafo igual à do PBR embutido na GPU.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-075

- **Title:** Recarga de shaders e materiais 3D no desenvolvimento
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Compilador de shaders e biblioteca de shaders 3D.

Recarga de shaders e materiais 3D no desenvolvimento: um `.shader`, `.materialgraph` ou material salvo recompila e troca o programa de forma atômica, mantém o último programa válido quando a compilação falha e mostra o erro com arquivo e linha na tela de erro e no terminal do `haylen app run`. Testes: CPU com o servidor de desenvolvimento simulado, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-076

- **Title:** Núcleo do graphics3d::Renderer em engine/src/3d/graphics/
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Progress:** A linha do renderizador 3D está no `main` até `297e11f33`, e a execução completa 46941708077 passou em todos os jobs. Feito: o renderizador é plugin e fonte de quadros do compositor, com filas de opacos, recortados e misturados, profundidade float invertida, instâncias que ficam na GPU, culling e listas de luz no job system, nenhuma alocação num quadro repetido, luzes em clusters, G-buffer fino, camadas, `graphics3d.newRenderWorld()` e `graphics3d.render`. Falta: as filas de céu e de sobreposição, instâncias num storage buffer no nível moderno, o prepass de profundidade opcional, os planos de recorte, o canal de velocidade do G-buffer, o `tree.scene` do `nodes3d` e o teste de 1000 malhas embaralhadas no NullDevice.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Núcleo do `graphics3d::Renderer` em `engine/src/3d/graphics/`: forward no nível portátil e forward com clusters de luzes no nível moderno, filas de opacos, recortados por alfa, céu, transparentes e sobreposições, chaves de ordenação (pass, pipeline, material, geometria e faixa de distância), dados persistentes de cena na GPU (instâncias num buffer de storage no nível moderno e em arrays de uniform no portátil), preparação das listas em jobs sem Lua, profundidade prévia opcional quando compensa, um G-buffer fino (normal, rugosidade e velocidade) para os efeitos de espaço de tela, os planos de recorte do item de recorte, e nenhuma alocação num quadro que desenha o que o anterior desenhou. O renderizador desenha uma `graphics3d::Scene`, os dados de render em arrays contíguos (instâncias de malha, luzes, sondas, decalques e o ambiente, com as transformações de mundo), que o app monta direto ou que uma árvore de nós `nodes3d::NodeTree` mantém pelos seus componentes em lote, de modo que o `graphics3d` não depende de `nodes3d`, do `lighting3d` nem da física, e a fase de nós vem depois desta. Em Lua, `graphics3d.newRenderWorld()` e `graphics3d.render(scene, camera, options)` dentro do gancho `render` de uma cena gravam uma visão 3D ordenada com os canvases 2D, e uma árvore de nós passa a sua cena como `tree.scene`. Testes: NullDevice da sequência de um quadro e de zero alocação com `test::AllocationTracker`, NullDevice de mil malhas opacas gravadas em ordem embaralhada que dão a mesma imagem com menos trocas de pipeline, GPU de profundidade (o triângulo perto vence com a limpeza de profundidade certa), GPU de cubo e esfera iluminados com HUD 2D em todas as APIs (que entra com o material PBR padrão e a luz direcional dos seus itens), Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-077

- **Title:** Planos de recorte e cortes de seção
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Planos de recorte e cortes de seção: planos de recorte da câmera, de um material e de uma subárvore de nós (um grupo de recorte que vale para tudo o que fica sob o nó), em modo de união ou de interseção, recortando também as sombras quando o app pede, com tampas de seção preenchidas pelo stencil (a face cortada aparece sólida com a cor do material ou de uma tampa própria), até o limite de planos da capacidade de cada API, recusado acima dele com a frase que diz o limite, pelas distâncias de recorte do hardware onde a API as tem e pelo descarte no fragmento onde não (o WebGL2 sem `WEBGL_clip_cull_distance` e o OpenGL ES 3.0), com a mesma imagem e o custo do descarte medido no Adreno 610. Em Lua, `camera.clipPlanes`, `material.clipPlanes` com `clipMode = 'union' | 'intersection'` e o componente de grupo de recorte de `nodes3d`. Testes: GPU de união, interseção, sombra recortada e tampa em todas as APIs, NullDevice do limite, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-078

- **Title:** Câmeras graphics3d::Camera
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Progress:** A linha do renderizador 3D está no `main` até `297e11f33`, e a execução completa 46941708077 passou em todos os jobs. Feito: projeções perspectiva, ortográfica, assimétrica, plano oblíquo e tela física fora do eixo, câmera física com EV100, viewport, máscara de camadas, limpeza, jitter, project, unproject e ray, profundidade logarítmica (G3D-007), estéreo em todos os layouts (G3D-006) e a câmera própria das ferramentas em primeira pessoa (G3D-005). Falta: a imagem de fundo e o céu, que espera o KB-137, o visor de lentes de celular, que espera o XR, e o componente de nó pelo KB-144.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Câmeras `graphics3d::Camera`: perspectiva, ortográfica, frustum assimétrico e oblíqua, planos perto e longe em metros, câmera física (distância focal e sensor em milímetros, abertura, obturador e ISO dando a exposição em EV), viewport e recorte dentro do alvo, máscara de camadas, limpeza por cor, imagem 2D de fundo (esticada, cobrindo ou contida), céu, só profundidade ou nada, jitter para o TAA, conversões tela e mundo (projetar, desprojetar e raio a partir de um ponto da tela), mudança de tamanho e densidade sem esticar, profundidade logarítmica como alternativa onde a profundidade reversa não tem precisão (WebGL2 e OpenGL ES sem controle de recorte), câmera estéreo fora de XR (lado a lado, em cima e embaixo, anáglifo, barreira de paralaxe e linhas entrelaçadas), visor de lentes para celular com a correção da distorção e da aberração das lentes (a pose da cabeça vem de um `xr::Runtime`, como o de um plugin de sensores), projeção fora do eixo a partir dos cantos de uma tela física (perspectiva acoplada à cabeça para telas e salas de projeção), e mãos e armas em primeira pessoa desenhadas com campo de visão próprio e sem atravessar paredes. Em Lua, `graphics3d.newCamera(options)`, como `graphics2d.newCamera`, com propriedades (`camera.fov`, `camera.near`, `camera.position`) e métodos sem prefixo (`camera:project(point)`, `camera:unproject(x, y, depth)` e `camera:ray(x, y)`). Testes: CPU de um cubo de 1 m nas duas projeções, de 16:9 para retrato com mudança de densidade, de raio pela tela, dos dois olhos da câmera estéreo a uma distância entre olhos conhecida (matrizes de visão assimétricas e convergência certa), GPU, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de câmera, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-079

- **Title:** Controles de câmera prontos em graphics3d, com mouse, toque, teclado, gamepad e controle remoto de TV
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Controles de câmera prontos em `graphics3d`, com mouse, toque, teclado, gamepad e controle remoto de TV: órbita (alvo, distâncias mínimas e máximas em metros, inclinações mínimas e máximas, amortecimento, arrastar e zoom no cursor ou entre dedos, sem viradas de gimbal), arcball e trackball, voo livre com seis graus de liberdade, primeira pessoa (olhar com o ponteiro capturado, balanço que respeita o movimento reduzido da acessibilidade), terceira pessoa com braço de mola que encolhe ao bater na física 3D, mapa (arrastar, girar e inclinar visto de cima), trilho de cinema numa `Spline3D`, tremor por trauma com ruído, enquadrar um nó, uma caixa ou uma seleção (a distância pelo campo de visão e pelo aspecto, com transição suave) e transição suave entre câmeras como o `CameraRig` do 2D. Em Lua, `graphics3d.newCameraControl('orbit', camera, {target = node, minDistance = 2, owner = scene})`, com os tipos `'orbit'`, `'arcball'`, `'trackball'`, `'fly'`, `'firstPerson'`, `'thirdPerson'`, `'map'` e `'rail'`, e o controle que um plugin registra pela interface `graphics3d::CameraControl` aparece pelo nome do seu registro. Testes: CPU de cada controle com entrada gravada, Lua, projeto de testes com todos os dispositivos de entrada.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-080

- **Title:** Malhas
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Progress:** A linha do renderizador 3D está no `main` até `297e11f33`, e a execução completa 46941708077 passou em todos os jobs. Feito: `MeshData3D` com atributos por semântica, índices de 16 e 32 bits, submalhas, alvos de morph, juntas e pesos nos dados, caixa, esfera e cadeia de LOD, `Mesh3D` imutável ou dinâmica, normais por ângulo, tangentes MikkTSpace, validação e `graphics3d.newMesh`. Falta: desenhar morphs e skins, pelos KB-157 e KB-158, e o componente de nó pelo KB-144.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Malhas: `graphics3d::MeshData` na CPU (atributos por semântica intercalados ou separados, índices de 16 e 32 bits, submalhas com o espaço de material de cada uma, alvos de morph, pesos de skin, caixa e esfera de limites e a cadeia de LODs) e `graphics3d::Mesh` na GPU (imutável ou dinâmica com atualização por faixa, com uma faixa de desenho que desenha só parte dos índices), geração de normais por ângulo com ângulo de suavização, tangentes MikkTSpace, limites recalculados, e validação com frases claras (índice fora do buffer, NaN, triângulos degenerados ignorados de forma determinística). Em Lua, `graphics3d.newMesh{...}` com buffers de data view. Testes: CPU de cada validação, GPU de malha intercalada com índices de 16 e 32 bits em todas as APIs, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de malha e instâncias, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-081

- **Title:** Primitivas e geradores de geometria
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Primitivas e geradores de geometria: caixa, esfera UV e icosfera, cápsula, cilindro e cone truncado, plano e grade, quadrado, prisma, disco, anel, toro, nó de toro, o bule clássico de teste de sombreamento, tetraedro, octaedro, dodecaedro e icosaedro, poliedro genérico por vértices e faces com subdivisão, caixa arredondada, caixa de linhas (a grade de uma sala) e superfície paramétrica por função (em C++ e em Lua por lote, sem chamada por vértice), todos com segmentos, UVs e tangentes, mais forma 2D plana e extrusão de formas 2D com furos, chanfro e passos (`math::Polygon`), loft entre perfis, torno com tampas, tubo ao longo de uma `Spline3D`, varredura, texto 3D extrudado a partir dos contornos dos glifos pelo HarfBuzz, extrusão de caminhos SVG de `graphics::VectorImage`, superfícies NURBS tesseladas, arestas por ângulo e malha de arame. Testes: CPU de faces para fora com o sentido certo, emenda dos polos sem trincas nem NaN, extrusão com furos estanque e orientada, torno com normais certas, GPU, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-082

- **Title:** Utilitários de malha em graphics3d::MeshTools, que trabalham sobre MeshData em jobs sem Lua, com versão…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Utilitários de malha em `graphics3d::MeshTools`, que trabalham sobre `MeshData` em jobs sem Lua, com versão assíncrona em Lua: juntar malhas (com as submalhas e os materiais), soldar vértices por tolerância e por atributo, tirar e refazer índices, intercalar e separar atributos, separar por submalha, converter faixas em listas de triângulos, normais suavizadas com dobras por ângulo e separação de arestas, tangentes MikkTSpace, posições com skin e morph na pose atual calculadas na CPU (para picking, assados e exportação), simplificação pelo meshoptimizer com erro máximo e bordas travadas, subdivisão (Loop e Catmull-Clark) e tesselação de arestas longas, meshlets e a ordem de vértices e de overdraw, quantização de atributos, UVs geradas pelo xatlas em tempo de execução para conteúdo do usuário e assados dentro do app, preenchimento das bordas e costura das emendas de lightmaps, amostragem de pontos na superfície ponderada pela área ou por um atributo (para espalhar objetos, partículas e pelos), casco convexo, deformação de uma malha ao longo de uma `Spline3D` (na CPU e no shader de vértice), escultura por pincéis (puxar, alisar, achatar, inflar e apertar) com dados para desfazer, e a estimativa de bytes de cada malha. Em Lua, `graphics3d.meshTools` com `merge`, `weld`, `simplify`, `samplePoints` e os outros, com data views para os dados. Testes: CPU de cada utilitário (solda sem triângulo degenerado, simplificação dentro do erro, amostragem com a densidade esperada e semente determinística, deformação sem torção), Lua, benchmark.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-083

- **Title:** Linhas e pontos 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Linhas e pontos 3D: linhas com largura em metros ou em pixels, borda que se desvanece em um pixel em qualquer tamanho e API (a regra das curvas do `AGENTS.md` vale também em 3D), tracejado, faixas e laços de linhas, cor por vértice e juntas, e pontos com tamanho fixo, por vértice ou atenuado pela distância, com textura, rotação e cor por vértice, base dos desenhos de depuração. Testes: GPU em todas as APIs olhadas de perto, CPU, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-084

- **Title:** Instanciação e lotes
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Instanciação e lotes: malhas instanciadas com transformação, cor, pesos de morph, um `vec4` livre, atributos de instância próprios que o shader do material declara e visibilidade por instância, escrita em lote por data view, instanciação automática de malha e material iguais, junção de malhas estáticas ao carregar, lotes de geometrias diferentes num só draw (`graphics3d.newBatch{maxGeometries, maxVertices, maxIndices}`, com as geometrias num buffer comum, faixa, visibilidade, ordenação e culling por item e o draw múltiplo indireto onde a API tem, ou um draw por geometria no portátil), e culling na GPU com draws indiretos no nível moderno ou culling de instâncias na CPU em jobs no portátil. Testes: GPU com 100 mil instâncias sem draws por objeto em todas as APIs, CPU, Lua, benchmark `instancing-100k`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-085

- **Title:** Caminhos de render avançados, medidos antes de entrar
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Caminhos de render avançados, medidos antes de entrar: o caminho deferido completo entra só se o benchmark de mil luzes e decalques mostrar ganho sobre o forward com clusters, e nunca é imposto no celular, e meshlets com shaders de malha (Metal 3, Direct3D 12 e Vulkan onde o aparelho tem) entram só se o benchmark de geometria densa mostrar ganho, e o mesmo vale para o caminho de buffer de visibilidade, a tesselação por hardware (onde a API tem, nunca no WebGPU nem no WebGL2, com a subdivisão em compute como alternativa) e as consultas de raio por hardware (no Direct3D 12, no Vulkan e no Metal onde o aparelho tem, para sombras e reflexos exatos e para assar lightmaps na GPU), sempre com o caminho comum como alternativa explícita. Pronto com os números em `docs/tools/benchmarks.md` e a decisão registrada aqui.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-086

- **Title:** Traçado de caminhos progressivo no nível moderno
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Traçado de caminhos progressivo no nível moderno: uma visão 3D renderizada por traçado de caminhos em compute sobre a BVH de triângulos da cena num buffer de storage, com os mesmos materiais PBR e as suas extensões, as luzes, o céu e o ambiente amostrado por importância, que acumula amostras enquanto a câmera e a cena param, recomeça quando mudam e reduz o ruído no fim, para fotos de produto, renders de referência e o teste do forno branco do material PBR (uma esfera sob luz branca uniforme que some no fundo quando a energia se conserva), com `unsupported` e o motivo no nível portátil. Em Lua, `camera.pathTracing = {samples = 512, bounces = 8}` e `camera:pathTracingProgress()`. Testes: GPU de convergência contra uma referência e do forno branco em todas as APIs com compute, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-087

- **Title:** Culling
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Culling: frustum por visão (também nas visões de sombra), camadas, distância máxima e mínima por objeto em metros, e oclusão por oclusores rasterizados na CPU em jobs (nível portátil) e por Hi-Z na GPU (nível moderno), com oclusores gerados a partir de malhas simplificadas e contagens de culling nas estatísticas. Testes: CPU de oclusão com teletransporte da câmera sem falsos cortes, GPU, benchmark `baseline-10k-meshes`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-088

- **Title:** Níveis de detalhe
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Níveis de detalhe: cadeias de LOD do arquivo ou geradas pelo meshoptimizer na preparação de modelos, escolha por tamanho na tela com viés e histerese, transição por pontilhado sem estalo, faixas de visibilidade com HLOD (um grupo trocado por uma malha unida de longe) e impostores octaédricos e billboards de objetos para o que está muito longe, assados por `haylen app bake impostors`. Testes: CPU de escolha e histerese e do assador, GPU da transição e da troca para o impostor, benchmark de estalos e alocações limitados.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de grupo de níveis de detalhe, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-089

- **Title:** Transparência
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Transparência: ordenação estável de trás para frente por objeto, recorte por alfa, alfa por hash estocástico e alfa para cobertura com MSAA, alfa pré-multiplicado, política de escrita de profundidade, OIT ponderado (em alvos float onde a mistura de float existe, com a alternativa ordenada explícita), pass de refração com cópia da cena e transparência de dois lados em dois passes. Testes: GPU de três objetos sobrepostos estáveis, de folhagem com hash e de OIT em todas as APIs.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-090

- **Title:** Várias visões e alvos
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Várias visões e alvos: visões em `graphics::RenderTarget` com cor, profundidade, MSAA e HDR, uma câmera de grupo que desenha várias subcâmeras em viewports de um mesmo alvo com uma só preparação da cena (painéis de várias câmeras e as visões de XR fora de um runtime), captura em cubemap e em panorama de 360 graus (equirretangular, mono ou estéreo, para fotos e vídeos de VR), minimapa, tela dividida, imagem dentro da imagem, espelhos planos, refratores planos e portais com plano de recorte oblíquo, câmeras secundárias atualizadas por intervalo, e o alvo usado como textura de materiais 3D e de sprites 2D. Testes: GPU de cada caso em todas as APIs, NullDevice de feedback recusado, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-091

- **Title:** Antisserrilhado
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Antisserrilhado: MSAA no forward, FXAA, SMAA, TAA com velocidade, histórico, rejeição por vizinhança, jitter e histórico zerado em cortes de câmera, teletransportes e mudanças de tamanho, antisserrilhado especular (variância das normais na rugosidade), alfa para cobertura e superamostragem (para capturas e telas pequenas), escolhidos por câmera, e capturas em ladrilhos maiores que o limite de textura do aparelho (fotos em alta resolução com o pós sem emendas). Testes: GPU de cada modo em todas as APIs e de fantasma limitado no TAA com objetos em movimento, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Progress

- Está no `main` de `ef4740e3f` a `a8fdc58bf`: TAA com jitter de Halton, histórico, recorte por variância e zerado por `camera:cut()`, mudança de tamanho e `world:teleport`, FXAA, SMAA próprio com a cobertura calculada no shader e a busca nas diagonais (o erro nas bordas de um quadrado girado cai de 0,098 para 0,047 e os cantos ficam melhores que sem ela), `Camera3D::resolutionScale` de 0,25 a 4 e capturas em ladrilhos sem emendas por `graphics3d.capture`, com uma faixa de guarda, a exposição e o brilho dos flares medidos numa vista inteira e o que muda nos ladrilhos listado em `changes`. O CI completo 47249420471 e o lote batch34 passaram. Falta o alfa para cobertura, que vem com a transparência do KB-089.

#### Attachments

- None

### KB-092

- **Title:** Escala de resolução
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Escala de resolução: resolução dinâmica guiada pelo tempo de GPU com orçamento, ampliação espacial com nitidez, ampliação temporal sobre o TAA, taxa de sombreamento variável por uma imagem de taxa guiada pelo movimento e pelo contraste onde a API tem (Direct3D 12, Vulkan e os mapas de taxa de rasterização do Metal), o ampliador do sistema por opção onde a plataforma oferece (MetalFX nas plataformas Apple), e a resolução fixa baixa ampliada pelo vizinho mais próximo para 3D em estilo pixel art, com a UI e o 2D sempre na resolução nativa. Testes: GPU da ampliação, CPU do controlador de orçamento, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-093

- **Title:** Pipeline HDR e cor
- **Status:** testing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Progress:** A linha do renderizador 3D está no `main` até `297e11f33`, e a execução completa 46941708077 passou em todos os jobs. Feito: alvo RGBA16F, exposição manual e física, tone mapping AgX, ACES, neutro ou nenhum, resolve de MSAA pesado pelo brilho e luz linear. Na branch `graphics3d-names` (`5b0ecfb8f`), ainda fora do `main`: Reinhard estendido com `camera.whitePoint`, Cineon, looks do AgX (base, punchy e golden) com as matrizes exatas do Rec. 2020, `camera.grading` (balanço de branco, matiz, saturação, contraste, brilho, lift, gamma e gain), LUTs 3D `.cube`, `.3dl` e em tira como o asset `colorLut` com leitor de entrada hostil e fuzzer, exposição automática na GPU por redução de log-luminância com `speedUp` e `speedDown`, o teste G3D-010 e testes de GPU de HDR 16F com AgX e ACES contra cores de referência calculadas em precisão dupla. Decisão do modo de 8 bits, já feita na branch (`c5a607944`): `camera.colorFormat` (`rgba16Float`, `rg11B10Float`, `rgba8Srgb` ou o formato do aparelho) e `graphics3d.colorFormat()`. Em 8 bits o material grava a luz comprimida por x/(1+x), e a saída e a passada de luminância a expandem com `haylen_expand_light` do bloco `haylen/tone3d.glsl`, que guarda a cópia única de cada curva, então a gradação, as LUTs e a exposição automática funcionam em todo formato. A cor de limpeza é comprimida na CPU. A primeira forma, com as curvas no `mesh3d`, aumentava o `mesh3d.shader` em 28 % (+1,9 MB). Medido contra o `main` (MSL de macOS, iOS e simulador): `mesh3d` de 6.678.696 para 6.706.520 bytes (+27.824, +0,42 %), `output3d` de 18.143 para 164.128 (quase tudo da parte 1: 24 variantes de curva, tabela e exposição em vez de 4, e uns 17 KB da biblioteca de curvas), e o novo `exposure3d` com 7.912. A mistura e o resolve em 8 bits misturam luz comprimida: 50 % de preto sobre a luz x deixa x/(2+x) em vez de x/2, um terço a menos sobre o branco e 0,67 em vez de 2 sobre luz 4 vezes o branco, como `docs/3d/rendering.md` explica e um teste de GPU mostra (0,5 em float contra 1/3 em 8 bits). Em 8 bits as superfícies opacas e a cor de limpeza ficam a 3/255 do formato do aparelho em toda curva. Portões no Mac: formato, pytest, `haylen test` e os 32 testes de GPU 3D no Metal. Decisão dos espaços de cor: cada textura declara `srgb` (o padrão das imagens), `displayP3` ou `linear`, o glTF marca as texturas de dados como lineares, e um encaixe de dados que recebe uma textura de cor falha com uma frase clara. Uma textura `displayP3` é convertida no envio para sRGB estendido em RGBA16F, então o 3D guarda a gama inteira e o AgX a comprime mantendo o matiz, e o 2D desenha os mesmos valores de hoje para toda cor dentro do sRGB. A saída fica em `camera.outputColorSpace` (`srgb`, `displayP3` e `linear`) no alvo de cada vista, e a saída da janela em Display P3 é do KB-094. Feito também na branch (`2a21ae88a`): `Texture::ColorSpace` (`srgb`, `displayP3` e `linear`) nas opções, em `texture.colorSpace` e na opção `colorSpace` dos assets, com `graphics::TextureImage` preparando as imagens fora da thread do quadro e o Display P3 em sRGB estendido de meia precisão, o `Material3D` recusando texturas de dados não lineares, e um teste de GPU do 2D em que uma textura Display P3 desenha a 1/255 das mesmas cores sRGB. O tone mapping passou a ser shaders com nome, registrados por `Renderer3D::addToneMapping` (`graphics3d.addToneMapping` em Lua), que as seis curvas do motor, os apps e os plugins usam igual, com a biblioteca pública `haylen/output3d.glsl`, `camera.toneSettings` e `camera.outputColorSpace`, e o G3D-010 mostra uma curva do próprio projeto de testes. Os pacotes de saída passaram de 179.808 para 224.898 bytes no total. Portões no Mac: formato, pytest, `haylen test`, GPU no Metal e o projeto de testes headless 484/484. Está no `main` de `176b7fa1a` a `b38987dd2`, com o CI completo 47111390103 e o lote batch33 verdes, e as capturas do G3D-010 na pasta do dono. O histograma em compute depende do KB-046, e até lá a exposição usa a redução portátil.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Pipeline HDR e cor: alvos RGBA16F ou R11G11B10F (no WebGL2 e no OpenGL ES 3.0 só onde o aparelho dá alvos de float renderizáveis, e onde não dá a luz vai para um alvo RGBA8 comprimida de forma reversível por x/(1+x), que a saída expande antes da mesma exposição, gradação e tone mapping do caminho em float, com a mistura e o resolve em luz comprimida documentados, informado pelo formato da câmera), exposição manual, física (da câmera) e automática (histograma em compute no nível moderno, redução por mips no portátil, com velocidade de adaptação), tone mapping ACES, AgX com looks, Reinhard estendido, Cineon, neutro, linear e um tone mapping próprio por um shader do app ou de um plugin, gradação de cor por LUT 3D (arquivos `.cube` e `.3dl` e tiras de LUT em imagem), balanço de branco, lift, gamma e gain, saturação, contraste, matiz e brilho, o espaço de cor de cada textura de entrada (sRGB, Display P3 ou linear) levado ao espaço linear de trabalho no envio, e o espaço de cor de saída. Testes: GPU de HDR 16F para sRGB com ACES e AgX contra cores de referência, sem corte fora da política, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-094

- **Title:** Saída HDR em telas HDR onde a plataforma oferece, com o pico de brilho da tela lido pela API do sistema, o…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Saída HDR em telas HDR onde a plataforma oferece (EDR nas plataformas Apple, swapchain HDR10 e scRGB no Windows, HDR do Android e o mapeamento de tons estendido do WebGPU), a saída da janela em Display P3 onde a plataforma oferece (`colorspace` do `CAMetalLayer`, o `colorSpace` do canvas do WebGPU e o `drawingBufferColorSpace` do WebGL2, Display P3 do Vulkan e do EGL no Android, e `unsupported` no Windows e no Linux, que não têm swapchain P3 sem HDR), com o 2D e a UI levados ao mesmo espaço pelo compositor, com o pico de brilho da tela lido pela API do sistema, o tone mapping ajustado a ele e a UI e o 2D no branco de referência. Testes: GPU do formato da swapchain, checagem em aparelho com tela HDR, documentado onde não existe.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-095

- **Title:** Bloom, brilho e luz
- **Status:** testing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Bloom, brilho e luz: bloom físico por cadeia de mips com limiar suave, sujeira de lente, flares de lente (elementos com textura, tamanho, cor e distância ao longo da linha da luz, escondidos aos poucos pela oclusão lida da profundidade), raios de luz (light shafts) a partir do sol e de luzes fortes, e brilho de emissivos acima de 1. Testes: GPU em todas as APIs, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Progress

- Está no `main` de `5e37815c9` a `e1a68542d`: a interface `PostEffect3D` por nome, que apps e plugins usam, o bloom físico por cadeia de mips com limiar suave e sujeira de lente, os flares de lente com a visibilidade de cada luz medida numa passada própria, e os raios de luz em passos iguais até a luz. O CI completo 47249420471 e o lote batch34 passaram, e as capturas estão na pasta do dono.

#### Attachments

- None

### KB-096

- **Title:** Efeitos de espaço de tela
- **Status:** testing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Progress:** A linha do renderizador 3D está no `main` até `297e11f33`, e a execução completa 46941708077 passou em todos os jobs. Feito: G-buffer fino, o ponto de extensão `ViewEffect3D` e o SSAO em um quarto da resolução com blur que respeita a profundidade (G3D-008). Falta: GTAO no nível moderno, SSR, SSGI, sombras de contato e o denoiser.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Efeitos de espaço de tela: oclusão de ambiente (SSAO no portátil e GTAO no moderno, com meia resolução e desfoque que respeita profundidade), reflexos de espaço de tela com a alternativa por sondas e céu, iluminação global de espaço de tela no nível moderno (no portátil, a luz indireta das sondas e dos lightmaps, informada como `fallback`) e sombras de contato por marcha de raio curta, com a redução de ruído espacial e temporal (por reprojeção com o histórico) que esses efeitos e o traçado de caminhos usam, cada um com limites de leitura conferidos. Testes: GPU sem leituras inválidas nas bordas em todas as APIs, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Progress

- Está no `main` de `176b7fa1a` a `897ca81a0`, junto com o KB-093: níveis de GPU por `graphics3d.tier()`, movimento e histórico, um redutor de ruído compartilhado, oclusão de ambiente por horizontes no nível moderno e pela hemisfera no portátil, sombras de contato, reflexos e iluminação global de tela, e o reflexo da luz ambiente e hemisférica como um céu. As variantes leem as três imagens de tela num estado só, com uma imagem preta de 1x1 quando um efeito não escreve, e o `mesh3d` cresceu cerca de 0,85 MB por alvo. O CI completo 47111390103 passou em todos os jobs, e o lote batch33 passou cada commit sozinho, GCC, AddressSanitizer, Vulkan, OpenGL, WebGL2 e WebGPU. Os laços dos shaders de efeito terminam pela condição, porque o SwiftShader antigo do emulador compila `continue` e `return` dentro de laços errado, o que o KB-427 leva ao compilador.

#### Attachments

- None

### KB-097

- **Title:** Efeitos de câmera
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Efeitos de câmera: profundidade de campo com bokeh (foco perto e longe em metros, ou da câmera física), desfoque de movimento por objeto com velocidade, aberração cromática, vinheta, grão de filme, distorção de lente, tilt-shift, desfoque radial e de zoom, nitidez, e todos respeitando a opção de movimento reduzido da acessibilidade onde cabe. Testes: GPU em todas as APIs, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-098

- **Title:** Efeitos estilizados de pós
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Efeitos estilizados de pós: contorno por profundidade, normal e ID (para o visual de desenho), contorno de seleção (cor das partes visíveis e das escondidas, espessura, brilho e pulso), detecção de bordas, pixelização com o realce das bordas por profundidade e normal, posterização, pontilhado, meio-tom, tela de pontos, glitch, rastro de imagem anterior, sépia, filme sem branqueamento, colorir, dois tons de filme antigo, caleidoscópio, espelho, texto em caracteres ASCII, tela de tubo (linhas de varredura, máscara de fósforo e curvatura), visual de console antigo (baixa resolução com pontilhado, com os vértices encaixados na grade da tela e as texturas sem correção de perspectiva como opções do material), desfoques gaussiano, de caixa e bilateral, e a visão de daltonismo e as cores do pós 2D de hoje também nas visões 3D. Testes: GPU em todas as APIs, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-099

- **Title:** Pós por visão em Lua e C++
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Pós por visão em Lua e C++: `camera.post = {bloom = {...}, toneMapping = 'agx', ...}` com opções em camelCase e chaves desconhecidas recusadas, máscaras de pós por camada e por stencil, materiais de pós próprios em pontos fixos da cadeia (antes do tone mapping, depois dele e na saída), e transições entre duas renderizações 3D (fundir, varrer e dissolver) ligadas às transições de cena de hoje. Testes: GPU, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-100

- **Title:** Visões de depuração e estatísticas do 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Visões de depuração e estatísticas do 3D: arame, normais, UVs com xadrez, overdraw, complexidade de luz, cascatas coloridas, mip usado, LOD em cores, canais (cor base, rugosidade, metálico, oclusão), velocidade e profundidade, escolhidas por console e por Lua, e `graphics3d.stats()` com draw calls, triângulos, instâncias, objetos cortados, projetores de sombra, pipelines, memória de texturas e de malhas, tempo de GPU por pass e recursos degradados, também no `debug.stats()` e na janela de estatísticas. Testes: NullDevice das contagens, GPU de cada visão, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-101

- **Title:** Desenho de depuração 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Desenho de depuração 3D: linhas, caixas, esferas, setas, frustums, eixos, grade e grade polar, planos e textos no mundo, e os ajudantes prontos de cada objeto (a caixa de limites de um nó, o esqueleto, o frustum de uma câmera, o gizmo de cada tipo de luz com o alcance e o cone, as sondas de luz e de reflexo, o cone de uma fonte de áudio, as normais e as tangentes dos vértices, o caminho de uma animação, a octree e a BVH, e um visor de texturas com camada, face e mip, também para os mapas de sombra), com ou sem teste de profundidade, por um quadro ou por um tempo, em `graphics3d.debug` e como desenhadores do `DebugPlugin`, usados pela física, navegação, animação e áudio 3D quando os desenhos de depuração estão ligados. O desenho fica no núcleo, e o binding de `graphics3d.debug` fica em `engine/lua/src/3d/graphics/`, com os testes de Lua em `engine/lua/tests/3d/graphics/`. Testes: GPU, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-102

- **Title:** Billboards, sprites e texto no mundo
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Billboards, sprites e texto no mundo: billboards esféricos e cilíndricos com o tamanho em metros no mundo ou fixo na tela, sprites 3D com quadros de atlas e animações do `animation2d` reaproveitados, e texto 3D com as fontes de distância do módulo de texto, contorno, teste de profundidade opcional e tamanho constante na tela, com o mesmo layout de texto (bidi, quebra e emojis) do 2D. Testes: GPU em todas as APIs, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de sprite e texto no mundo, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-103

- **Title:** GUIs no mundo
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

GUIs no mundo: um `ui::Gui` desenhado numa textura sobre um quadrado ou painel curvo 3D com o tamanho em metros, na resolução que o painel cobre na tela, para que o texto fique nítido de perto e em ângulo, com entrada por raio (mouse, toque, controles e mãos de XR), navegação por foco, a árvore de acessibilidade mantida e a mesma regra de ponteiro por camadas das GUIs de hoje, usado em painéis de XR e telas dentro do jogo. Testes: CPU do raio e do foco, GPU, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de GUI no mundo, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-104

- **Title:** Rótulos e marcadores presos ao mundo
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Rótulos e marcadores presos ao mundo: nós de GUI de `haylen.ui` postos na tela a cada quadro a partir de um ponto ou de um nó 3D (nomes sobre personagens, anotações de produto e marcadores de objetivo), com escala pela distância opcional, escondidos ou esmaecidos quando a profundidade da cena os cobre, presos à borda da área segura com uma seta quando o ponto sai da tela, ordenados pela distância, com a regra de ponteiro e de foco das GUIs e desenhados na resolução nativa da UI. Em Lua, `gui:anchorTo(node, {offset = ..., occlusion = 'hide' | 'fade' | 'none', clampToScreen = true})`. Testes: CPU da projeção e da borda, GPU da oclusão, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-105

- **Title:** Picking
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Renderizador 3D.

Picking: por raio na CPU contra a BVH das malhas (nó, triângulo, ponto, normal e UV), contra pontos e linhas com um limiar em metros ou em pixels, sprites, instâncias e lotes (com o índice do item) e malhas com skin e morph na pose atual, e por buffer de IDs na GPU com leitura assíncrona, com a UI sempre na frente do 3D. Testes: CPU, GPU de picking igual em todas as APIs, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-106

- **Title:** Leitor de glTF 2.0 em haylen::gltf (engine/src/3d/gltf/)
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Finished:** 2026-11-26
- **Progress:** No `main` (`6d5518e9e`): o leitor `haylen::gltf` lê arquivos glTF 2.0 em documentos de dados de CPU, com `haylen.gltf` em Lua, e recusa cada arquivo que quebra uma regra do formato com o arquivo, o objeto e a regra. Junto vieram o limite de profundidade do JSON (`f57e87685`), o JSON com número grande demais (`e222b873b`) e `assets::Manager::acquireAsync` (`c7f4a9849`). Passou com GCC e clang em árvores novas, e o fuzzer do glTF rodou 10 minutos sem falha. A próxima execução completa dá a prova de todas as plataformas.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Leitor de glTF 2.0 em `haylen::gltf` (`engine/src/3d/gltf/`): o `.gltf` em texto e o contêiner GLB (magia, versão 2 e tamanhos dos pedaços JSON e binário), o JSON do glTF pelo nlohmann/json, accessors com sparse, normalizados, intercalados e com passo, validação de cada offset, tamanho e contagem como entrada hostil (incluindo estouro em 64 bits, índices fora do limite, NaN, quaternion não finito, ciclos de nós, matriz e TRS juntos onde a especificação proíbe e tempos de animação não monotônicos), limites de contagem e de bytes, buffers e imagens no pedaço binário do GLB, em arquivos ao lado por URI relativa que fica dentro do pacote (um caminho absoluto, um `..` que sai do pacote ou um esquema de rede recusados com a frase que diz que um glTF lê só arquivos do pacote) ou em URIs `data:` em base64 com limite de bytes, buffers lidos por faixa pelo `io::PackageReader` e erros que dizem o caminho do elemento no JSON. Entrada nova no fuzzer de `engine/tests/fuzz/`. Testes: CPU com fixtures negativas (GLB truncado, magia errada, tamanho declarado errado, JSON corrompido, accessor fora do buffer, índice sparse duplicado, URI `../` que sai do pacote, caminho absoluto, URI de rede, `data:` acima do limite e base64 inválido) e positivas de cada forma (GLB, `.gltf` com arquivos ao lado e `.gltf` com `data:`) em `engine/tests/data/gltf/` com nomes em dash-case.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-107

- **Title:** O núcleo do glTF 2.0 inteiro, sem nada para depois
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Progress:** O núcleo do formato está no `main` com o leitor do KB-106 (`6d5518e9e`). Os testes de GPU esperam o renderizador 3D.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

O núcleo do glTF 2.0 inteiro, sem nada para depois: várias cenas com a cena padrão, hierarquia de nós com matriz ou TRS, todos os modos de primitiva (pontos, linhas, laço e faixa de linhas, triângulos e faixa e leque de triângulos), primitivas com e sem índices, todos os tipos de accessor (escalar, `VEC2` a `VEC4` e `MAT2` a `MAT4` com cada tipo de componente, normalizados, intercalados por `byteStride` e sparse), todos os samplers com cada filtro de ampliação e de redução e os modos de repetição (repetir, espelhar e prender à borda) por eixo, imagens PNG e JPEG por arquivo ao lado, `data:` ou `bufferView`, o metálico-rugosidade inteiro (cor e fator base, metálico, rugosidade, normal com escala, oclusão com força e emissão), `doubleSided`, `alphaMode` (`OPAQUE`, `MASK` e `BLEND`) e `alphaCutoff`, os conjuntos de coordenadas de textura além do primeiro escolhidos por `texCoord`, cores de vértice `COLOR_0` em RGB e em RGBA, câmeras perspectiva (com e sem `zfar`) e ortográfica, skins com juntas, `inverseBindMatrices` e `skeleton`, mais de um conjunto de juntas e pesos (`JOINTS_n` e `WEIGHTS_n`), alvos de morph com posição, normal e tangente e os pesos padrão da malha e do nó, animações de todos os caminhos (translação, rotação, escala e pesos) com STEP, LINEAR e CUBICSPLINE, o material padrão da especificação para a primitiva sem material, `asset` e `extras` expostos ao app e todas as regras de validação da especificação. Testes: CPU com as fixtures originais (cubo, cilindro, icosfera, hierarquia com escala negativa e instâncias, personagem com skin, morph, luz e câmera, grade de materiais 7x7) e com uma fixture por recurso do núcleo, GPU de cada uma em todas as APIs.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-108

- **Title:** Extensões de material e de textura do glTF, todas as ratificadas no registro do Khronos e na mesma fase do…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Extensões de material e de textura do glTF, todas as ratificadas no registro do Khronos e na mesma fase do leitor: `KHR_materials_emissive_strength`, `KHR_materials_ior`, `KHR_materials_specular`, `KHR_materials_transmission`, `KHR_materials_volume`, `KHR_materials_clearcoat`, `KHR_materials_sheen`, `KHR_materials_iridescence`, `KHR_materials_anisotropy`, `KHR_materials_dispersion`, `KHR_materials_retroreflection`, `KHR_materials_unlit`, `KHR_materials_variants`, `KHR_texture_transform`, `KHR_texture_basisu` e `EXT_texture_webp` (imagens WebP pelo leitor de imagens da engine), mais a `KHR_materials_diffuse_transmission`, candidata a release no registro, pela regra das extensões em andamento do item de geometria e cena. Cada uma tem fixture em `extensionsRequired`, teste de leitura, teste de material e imagem de referência. O `EXT_texture_avif` não tem suporte, pela decisão do formato: um arquivo que o exige em `extensionsRequired` falha com a frase que nomeia o formato de imagem AVIF, e um que só o usa carrega a imagem de reserva que a textura declara.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-109

- **Title:** Extensões de geometria, cena e comportamento do glTF, todas as ratificadas no registro do Khronos e na mesma…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Extensões de geometria, cena e comportamento do glTF, todas as ratificadas no registro do Khronos e na mesma fase do leitor: `KHR_draco_mesh_compression` (decodificador Draco), `KHR_mesh_quantization`, `EXT_meshopt_compression` (decodificador do meshoptimizer), `EXT_mesh_gpu_instancing`, `KHR_lights_punctual`, `KHR_node_visibility`, `KHR_animation_pointer` (todo caminho de propriedade que a extensão anima), `KHR_xmp_json_ld` (metadados e licença expostos), `KHR_node_selectability` e `KHR_node_hoverability` (para o picking), `KHR_gaussian_splatting` (para os splats) e `KHR_interactivity`, cujo grafo de comportamento roda pelo item de grafos de comportamento do glTF na fase de nós. Entram também as extensões EXT de vários fabricantes que casam com recursos do plano, `EXT_lights_ies` (perfis IES), `EXT_lights_image_based` (o ambiente e o IBL) e `EXT_mesh_manifold` (malhas fechadas para CSG e física), e a `MSFT_lod`, que traz as cadeias de LOD do arquivo. As extensões em andamento no registro, candidatas a release, rascunhos em revisão e propostas, entram todas na mesma fase do leitor, com fixture e teste, lidas pelo texto do commit do registro que a engine fixa e seguindo cada nova revisão no mesmo pino: a `KHR_materials_diffuse_transmission` e a `KHR_meshopt_compression` (a segunda com o filtro de cor e o fluxo v1 do meshoptimizer, enquanto a preparação de modelos escreve a `EXT_meshopt_compression` ratificada), a `KHR_physics_rigid_bodies` com a `KHR_collision_shapes` (para a física 3D), a `KHR_accessor_float64` (lida em double, que as posições de mundos grandes guardam, e convertida para float onde o dado vai à GPU), a `KHR_materials_subsurface` (pelo subsurface do material PBR), a `KHR_texture_procedurals` e a `EXT_texture_procedurals_mx_1_39` (os grafos procedurais assados em texturas na carga, um passe de GPU por nó com os programas pré-compilados de cada tipo de nó, já que o runtime nunca compila shaders, e compilados para o contrato de superfície pela preparação de modelos quando o perfil pede), a `KHR_texture_video` (pelas texturas vivas) e a `KHR_audio_graph` (fontes e ouvinte posicionais pelo áudio 3D). Uma extensão que entra no registro ganha a sua linha neste item na mesma mudança que move o pino. As arquivadas (`KHR_materials_pbrSpecularGlossiness`, `KHR_techniques_webgl` e `KHR_xmp`) e as de um só fabricante fora desta lista seguem a regra geral: uma extensão exigida que a engine não conhece falha com a frase que a nomeia, e uma opcional que ela não conhece é ignorada. Um arquivo que exige a `KHR_materials_pbrSpecularGlossiness` falha assim no runtime, e a ferramenta de importação o leva pelo Blender, que converte o especular-brilho para o metálico-rugosidade num GLB novo. Testes: CPU e GPU de cada extensão com fixture, CPU da regra geral com uma extensão desconhecida exigida e opcional e com um arquivo que exige a `KHR_materials_pbrSpecularGlossiness`, pytest da importação desse arquivo pelo Blender gravado, e CPU de um arquivo que exige o `EXT_texture_avif` e de um que o oferece com reserva.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-110

- **Title:** Conformidade com o glTF 2.0, a prova do suporte de 100%
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Conformidade com o glTF 2.0, a prova do suporte de 100%: os modelos de exemplo oficiais do Khronos (`glTF-Sample-Assets`) e o validador oficial (`glTF-Validator`) rodam na CI, baixados num commit fixado com SHA-256 como toda dependência e guardados no bucket `haylen-ci` como as outras fontes que a CI baixa, nunca no repositório. São entradas de teste que a CI busca e não amostras, então a regra de arte feita para o projeto continua valendo para as amostras. Cada modelo de exemplo carrega sem erro em todas as APIs, os que trazem imagem de referência são comparados com ela dentro de uma tolerância, os que exigem uma extensão fora do suporte (as arquivadas e as de um só fabricante fora da lista) falham com a frase que a nomeia, e o validador não acusa erro em nenhum GLB que a ferramenta de importação e o exportador escrevem. Testes: GPU de cada modelo de exemplo em todas as APIs, o validador sobre as saídas da importação, da preparação e do exportador, pytest do download fixado, e os passos da matriz completa que o item de CI do 3D nomeia. Pronto quando o conjunto inteiro passa.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] Pronto quando o conjunto inteiro passa.
- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-111

- **Title:** Asset de modelo
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Asset de modelo: o tipo `model` (`.glb` e `.gltf`, pela decisão do formato) no `assets::Manager`, com a leitura, a descompressão de Draco e meshopt e a decodificação ou transcodificação de imagens no worker, o envio à GPU na thread do quadro dentro do orçamento de envio, o `graphics3d::Model` imutável (malhas, materiais, skins, clipes e modelos de nós), a instanciação numa árvore de nós com a forma do `nodes2d` (`tree:instantiate(model, overrides, parent)`), carga assíncrona com progresso, prioridade e cancelamento (sem vazamento nem callback atrasado), deduplicação por caminho e recarga no lugar no desenvolvimento. O asset lê como vem qualquer glTF 2.0 válido, sem preparação, saído do Blender ou de qualquer outra ferramenta, em todas as plataformas e na web, também nos apps que rodam pacotes de outros apps e no editor web, que abrem pacotes com GLB que ninguém preparou, e a preparação de modelos só melhora o tamanho e a velocidade. Um modelo também carrega a partir de bytes num data view, um GLB ou um `.gltf` com tudo em URIs `data:`, para o que o app baixa pela rede, recebe de um plugin ou guarda no seu armazenamento, com os mesmos limites hostis, e um `.gltf` com arquivos ao lado nesse caminho falha com a frase que diz para mandar um GLB (`gltf.loadAsync(view, {name = 'download.glb'})`, que devolve uma promise do `graphics3d.Model`). Todo outro formato chega a um app de um só destes dois jeitos: a importação o converte para GLB na máquina do desenvolvedor durante a preparação, ou um plugin do app o carrega em tempo de execução. Em Lua, `assets.load('models/ship.glb')` e `assets.loadAsync`. Testes: CPU de cancelamento em segundo plano e de um GLB sem preparação (sem meshopt, quantização, KTX2 nem LODs, com imagens PNG e JPEG) carregado como vem, GPU dele em todas as APIs, NullDevice, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-112

- **Title:** KTX2 e Basis Universal
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

KTX2 e Basis Universal: leitor próprio do contêiner KTX2 como entrada hostil (com fuzzer), supercompressão Zstd pelo zstd que a engine já tem, o transcodificador Basis Universal como dependência, transcodificando ETC1S e UASTC para o melhor formato do aparelho (ASTC, BC7, BC1 a BC5 ou ETC2) e para RGBA8 só como alternativa explícita registrada, com mips, cubemaps e arrays, KTX2 de formatos nativos e a memória informada, e a compressão na GPU em tempo de execução (BC1, BC3 a BC7, ETC2 e ASTC por compute no nível moderno) para texturas que o app gera, como pinturas do usuário, terrenos editados e capturas de sondas, com a textura sem compressão como alternativa explícita. Testes: CPU do leitor e dos perfis, GPU da transcodificação em todas as APIs e da compressão comparada ao codificador da ferramenta, fuzzer.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-113

- **Title:** Imagens HDR e EXR
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Imagens HDR e EXR: `.hdr` em float pelo stb_image que a engine já usa, `.exr` pela biblioteca que a fase de dependências escolher, com os limites de `graphics::Image`, conversão de panorama equirretangular para cubemap na GPU (compute ou fragmento), e luminância sempre finita. Testes: CPU com arquivos hostis, GPU da conversão, fuzzer.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-114

- **Title:** Imagens WebP
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-26
- **Progress:** No `main` (`185c90ec2`): as imagens WebP decodificam pelo libwebp v1.6.0, também dentro do glTF, e o teste das imagens com perda compara todo pixel com a decodificação do próprio libwebp, igual no x86 e no ARM. Passou com GCC e clang e no Vulkan. A próxima execução completa dá a prova de todas as plataformas.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Imagens WebP: `graphics::Image::decode` lê WebP com perda, sem perda e com alfa pelo decodificador da libwebp, com os limites de `Image::kMaxSide` e do maior lado que quem chama nomeia conferidos antes de alocar um pixel, como toda imagem, para texturas 2D e 3D, a UI, o `EXT_texture_webp` e os perfis de `textures`, em todas as plataformas. O AVIF não tem suporte, pela decisão do formato: uma imagem `.avif` é recusada com a frase que nomeia o formato. Em Lua, `assets.texture('images/hero.webp')` como qualquer imagem. Testes: CPU com arquivos hostis e com cada variante, GPU de uma textura WebP igual à PNG de referência, fuzzer, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-115

- **Title:** Perfis de compressão de texturas
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Perfis de compressão de texturas: a seção `textures` do `haylen.json` liga caminhos (por padrão glob) a perfis com a lista de formatos por plataforma, qualidade, mips, tamanho máximo, modo de normal map e espaço de cor, e o build do app codifica as texturas para KTX2 (UASTC, ETC1S ou ASTC e BC nativos), das imagens PNG, JPEG, WebP, HDR e EXR do app e das imagens de dentro dos glTF, pela ferramenta de host `haylen-model`, com cache por hash e o conteúdo protegido das releases funcionando igual. Testes: pytest da resolução dos perfis, CPU da ferramenta, verificação de Release.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-116

- **Title:** Preparação de modelos glTF no build
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Preparação de modelos glTF no build: a seção `models` do `haylen.json` liga caminhos (por padrão glob) a perfis de importação e de preparação, e o build do app, em Debug e em Release igual, passa cada glTF (GLB, `.gltf` e os GLB que a importação fez) de um caminho com perfil pela ferramenta de host `haylen-model` com o seu perfil, enquanto um caminho sem perfil chega ao pacote como está, porque a preparação é recomendada e nunca exigida: ordem de vértices e de overdraw do meshoptimizer, solda de vértices, quantização (`KHR_mesh_quantization`), compressão meshopt (`EXT_meshopt_compression`, e um glTF com Draco é lido como vem ou recomprimido pelo perfil), tangentes MikkTSpace onde faltam, cadeia de LODs pela simplificação, UV2 para lightmaps pelo xatlas, as imagens do glTF codificadas para KTX2 pelos perfis de `textures` (`KHR_texture_basisu`), as opções de animação, e a origem e a licença do arquivo guardadas no `KHR_xmp_json_ld`, com saída determinística (mesma entrada e perfil, mesmos bytes), cache por hash, o glTF preparado na mesma forma da origem (um GLB, ou um `.gltf` com os seus arquivos ao lado) e o arquivo de origem do app sem mudança. A mesma preparação roda no servidor de desenvolvimento de `haylen app run` e de `haylen app serve`, que converte e otimiza cada modelo mudado quando ele é salvo, antes de empurrá-lo ao app, de modo que um app que recebe o pacote de outra máquina recebe os modelos já preparados. Testes: CPU de ida e volta de posição, material e animação dentro do erro, pytest do perfil, do caminho sem perfil, do comando e do servidor de desenvolvimento que prepara ao salvar, `docs/3d/models.md` e `docs/tools/commands.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-117

- **Title:** Importação de modelos pela ferramenta de importação, o haylen-model com o comando haylen app import
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Importação de modelos pela ferramenta de importação, o `haylen-model` com o comando `haylen app import`: glTF e GLB entram direto, menos o glTF que exige uma extensão arquivada que o Blender converte, como a `KHR_materials_pbrSpecularGlossiness`, que passa pelo Blender como os outros formatos, e todo outro formato de modelo é um dos que o Blender importa sem extensões, conferidos no Blender 5.3 (FBX, OBJ com o seu MTL, STL, PLY, USD em `.usd`, `.usda`, `.usdc` e `.usdz`, Alembic, `.blend` e BVH, que traz só animação), enquanto o SVG continua imagem vetorial e nunca passa pela importação, convertido para GLB pelo Blender rodado sem janela (`--background --factory-startup --python` com o script de conversão que o pacote `tools/haylen` mantém e testa, que exporta em metros com Y para cima e aplica a escala que o perfil de `models` dá aos formatos sem unidade, como OBJ e STL), antes da otimização e da preparação do GLB. A ferramenta acha o Blender no lugar padrão de cada sistema (`/Applications/Blender.app/Contents/MacOS/Blender` no macOS, a pasta do Blender em Program Files no Windows e `blender` no `PATH` no Linux) ou no caminho que a variável `HAYLEN_BLENDER` nomeia, confere a versão mínima que o script declara e roda sem tela, também no Linux sem display com o Blender no `PATH` ou na variável, onde a CI testa a importação. Sem o Blender, a ferramenta ainda importa glTF, enquanto todo outro formato falha com a frase que diz para instalar o Blender ou exportar o modelo como glTF. O build do app, em Debug e em Release igual, converte cada arquivo de outro formato de `content/` com cache por hash e guarda no pacote preparado, no lugar dele, o GLB de mesmo nome com a extensão `.glb`, que o app carrega por esse caminho (`assets.load('models/ship.glb')` para um `models/ship.fbx`), um GLB que colide com outro arquivo do app falha com os dois nomeados, o `.mtl` de um OBJ é lido pela conversão e não entra no pacote, e o servidor de desenvolvimento converte ao salvar. O editor web, que não tem servidor, não converte nada: nele um modelo é um glTF ou um formato que um plugin carrega em tempo de execução. Um formato que um plugin listado do app carrega em tempo de execução chega ao pacote como está e não passa pela importação. O comando `haylen app import <origem> [--output <caminho de content>]` faz a mesma conversão uma vez e grava o GLB no `content/` do app, para quem quer guardar o resultado no repositório e fazer o build sem o Blender. A origem e a licença do arquivo ficam no `KHR_xmp_json_ld`. Testes: pytest do comando, do build e da busca do Blender com o Blender gravado, um caso que roda a ferramenta sem display (sem `DISPLAY` nem `WAYLAND_DISPLAY` no Linux), a conversão real de cada formato comum com ida e volta de posição, material e animação onde a decisão do Blender na CI manda, `docs/3d/models.md` e `docs/tools/commands.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-118

- **Title:** Exportadores
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Exportadores: `gltf.write(nodes, path, options)` grava no armazenamento do app (conteúdo feito pelo usuário, fotos de cenas e configurações de produto) um GLB com malhas, submalhas, materiais com as extensões que cada material usa, texturas em PNG, JPEG ou KTX2 dentro do pedaço binário, skins, alvos de morph, animações, câmeras, luzes, instâncias (`EXT_mesh_gpu_instancing`), visibilidade e `extras`, com quantização e compressão opcionais, meshopt pelo meshoptimizer que o runtime já tem ou Draco pelo codificador Draco, que só os apps que exportam com Draco ligam pela lista de módulos, e `gltf.writeAsync` prepara no worker e devolve uma promise. O `haylen-model` e as ferramentas de `tools/` escrevem GLB pelo mesmo escritor, e o comando `haylen app export <origem> --format <formato> --output <caminho>` exporta um GLB pelo Blender para os formatos que um item pede, como o USDZ da pré-visualização de AR do iOS e o OBJ, o STL e o PLY da impressão 3D, com a mesma busca do Blender e o mesmo erro sem ele. Ao lado dos modelos, `graphics.writeImage(texture, path, {format = 'png' | 'exr' | 'ktx2'})` grava texturas e alvos em PNG, em EXR para HDR e em KTX2 com mips, camadas e faces, e `graphics3d.writeSvg(scene, camera, path)` grava uma visão como imagem vetorial SVG (faces projetadas e ordenadas com as arestas) para diagramas e impressão. Testes: CPU de ida e volta de exportar e ler sem desvio de transformações, materiais, skins e animações, do GLB exportado aceito pelo leitor hostil e do EXR lido de volta em float, Lua, pytest do comando com o Blender gravado.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-119

- **Title:** Streaming de conteúdo 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Streaming de conteúdo 3D: o pedaço binário do GLB, os buffers ao lado de um `.gltf` e os mips de KTX2 lidos por faixa do pacote, da release protegida (pedaços HPAK) e do armazém de conteúdo, streaming de mips de textura com orçamento de memória guiado pelo mip que o renderizador pediu, despejo sob aviso de memória baixa, streaming de LODs de malha, texturas virtuais esparsas no nível moderno onde a API tem recursos esparsos (item medido, com o streaming de mips como alternativa), e os grupos `required`, `prefetch` e `onDemand` da entrega de conteúdo valendo para modelos e texturas sem mudança. Testes: CPU sem ler o arquivo inteiro (`test::AllocationTracker`), benchmark de carga fria e quente.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-120

- **Title:** Inspeção de glTF em Lua (haylen.gltf)
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Inspeção de glTF em Lua (`haylen.gltf`): `gltf.read(path)` devolve a descrição de um GLB ou de um `.gltf` (cenas, nós, malhas, materiais, nomes de animações, câmeras, luzes, extensões e `extras`) sem instanciar, para ferramentas e para apps que leem metadados. Testes: Lua, `docs/lua-api/gltf.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-121

- **Title:** Recarga e dependências de assets 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Recarga e dependências de assets 3D: um modelo depende das texturas, materiais e shaders que usa, a recarga no desenvolvimento segue a cadeia e troca no lugar, e `assets.dependencies(path)` lista o que um asset usa. Testes: CPU e Lua com o servidor de desenvolvimento simulado.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-122

- **Title:** Segurança de todos os parsers 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Assets e glTF.

Segurança de todos os parsers 3D: fuzzers do glTF (contêiner GLB, JSON, accessors e URIs `data:`), KTX2, WebP, HDR e EXR, decodificação de Draco e meshopt, navmesh, cena 3D, efeitos de partículas 3D e grafos de animação no `HAYLEN_BUILD_FUZZERS`, limites de bombas de descompressão, e o job de fuzz da CI rodando todos. Testes: corpus semeado com as fixtures, casos hostis reproduzidos como testes CPU.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-123

- **Title:** Modelo de material graphics3d::Material
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Progress:** A linha do renderizador 3D está no `main` até `297e11f33`, e a execução completa 46941708077 passou em todos os jobs. Feito: `Material3D` com modelos com e sem luz, alfa opaco, recorte e mistura, dois lados, opções versionadas e `graphics3d.newMaterial`. Falta a maior parte: shaders e grafos de material, os estados livres de mistura, profundidade e stencil, parâmetros por nome, variantes do glTF, o asset `.material3d` e o teste de pipelines compartilhados.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Materiais e shaders 3D.

Modelo de material `graphics3d::Material`: um shader (embutido, `.shader` próprio ou `.materialgraph` compilado), o estado de render (mistura pelos modos prontos, normal, aditivo, subtrativo, multiplicar e pré-multiplicado, ou por equações e fatores próprios de cor e de alfa, recorte de faces, teste e escrita de profundidade com a função de comparação, deslocamento de profundidade por material contra z-fighting, máscara de escrita de cor, stencil, modo de alfa, dois lados, sombreamento plano por face, pontilhado contra faixas, neblina e tone mapping que se desligam por material, fila e ordem de render) e etiquetas (tags) que passes próprios usam para escolher o que desenham, parâmetros por nome refletidos do shader (valores, texturas com sampler, transformação de UV e conjunto de UV), layout compartilhado para reaproveitar pipelines, valores por instância nos dados de instância e variantes de material do glTF. Um asset `.material3d` (JSON) descreve um material fora do código. Em Lua, `graphics3d.newMaterial{shader = ..., ...}` e propriedades por nome, com erro claro para parâmetro desconhecido. Testes: CPU, NullDevice de pipelines reaproveitados, GPU, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-124

- **Title:** Material PBR padrão completo
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Progress:** A linha do renderizador 3D está no `main` até `297e11f33`, e a execução completa 46941708077 passou em todos os jobs. Feito: metálico-rugosidade do glTF com as texturas base, metálico-rugosidade, normal, oclusão e emissiva, alfa recortado suavizado por MSAA, dois lados, cor de vértice, segundo UV e anti-aliasing especular (G3D-002, G3D-003). Falta: todas as extensões do glTF, os mapas extras, lightmaps, subsuperfície e a grade de referência 7×7.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Materiais e shaders 3D.

Material PBR padrão completo: metálico-rugosidade do glTF com todas as extensões (clearcoat, transmissão com espessura e atenuação de volume, IOR, especular, sheen, iridescência, anisotropia, dispersão, retrorreflexão, transmissão difusa e força de emissão), oclusão, normal map com escala em espaço de tangente ou de objeto, mapa de relevo convertido em normal, mapa de deslocamento nos vértices, emissão, modos de alfa (opaco, recorte, mistura e hash), dois lados com a normal de trás certa, cor de vértice, dois conjuntos de UV, transformação de textura, oclusão de paralaxe por mapa de altura, mapas de detalhe, mapeamento triplanar opcional, ladrilhamento estocástico contra a repetição das texturas, mapa de alfa separado, ambiente de reflexo próprio do material com intensidade e rotação, lightmap e oclusão no segundo conjunto de UV, flocos de pintura metálica sob o clearcoat, desvanecer por proximidade da câmera e por distância em metros (por alfa ou por pontilhado), subsurface (difusão de espaço de tela no nível moderno e luz envolvente no portátil, com orçamento de energia), oclusão especular e compensação de energia. Testes: GPU em todas as APIs da grade 7x7 de metálico e rugosidade (tendência da BRDF e conservação de energia), normal map com UVs espelhadas, clearcoat, vidro sobre xadrez, varredura de IOR, tecido com sheen, anisotropia seguindo a tangente, iridescência por espessura, subsurface, folhagem com hash e plano de dois lados, mais cor sRGB de entrada, luz linear e saída HDR sem gama dobrada.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-125

- **Title:** Outros modelos de luz embutidos, escolhidos por model no material
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Materiais e shaders 3D.

Outros modelos de luz embutidos, escolhidos por `model` no material: sem luz, Lambert, Blinn-Phong (barato para celulares antigos, com mapa especular), reflexo e refração por mapa de ambiente nos três (multiplicados, misturados ou somados à cor), toon (rampas de luz por textura de gradiente, borda e contorno pelo casco invertido), cabelo (cartões com dois lóbulos especulares anisotrópicos na direção dos fios), pelo por cascas (camadas deslocadas pela normal com densidade, comprimento e vento), matcap, normal, profundidade, distância (para sombras de luzes pontuais), só sombra (para receber sombra sobre o fundo real em AR), pontos, linhas e sprite. Testes: GPU de cada um em todas as APIs, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-126

- **Title:** Materiais com shaders próprios pelo contrato de superfície
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Materiais e shaders 3D.

Materiais com shaders próprios pelo contrato de superfície: um material usa um `.shader` do app ou de um plugin que implementa os ganchos de superfície, com uniforms e texturas refletidos, metadados para o inspetor e o editor lidos de anotações no shader (faixa, cor, lista de opções, unidade e grupo), validação de layout ao criar o material e recarga no desenvolvimento, e também shaders crus de vértice e fragmento sem o contrato de superfície para quem quer controle total do que desenha, com a profundidade escrita pelo fragmento onde o shader pede (objetos por marcha de raios sobre campos de distância que se cruzam certo com as malhas). Testes: GPU de um shader próprio com uniform e textura em todas as APIs, CPU da reflexão e das anotações, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-127

- **Title:** Coleções de parâmetros de cena e de visão
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Materiais e shaders 3D.

Coleções de parâmetros de cena e de visão: blocos de uniforms declarados nos shaders e preenchidos uma vez por quadro ou por câmera (vento com rajadas, tempo, pontos de interação que empurram grama, alvo de "ver através de paredes"), escritos em Lua por `graphics3d.setParameters('wind', {...})` e `camera:setParameters(...)` com o custo de uma escrita de uniform. Testes: GPU, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-128

- **Title:** Grafos de material na engine
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Materiais e shaders 3D.

Grafos de material na engine: o asset `.materialgraph` é compilado no build e no servidor de desenvolvimento (fase do compilador), e a API C++ e Lua monta e salva grafos para ferramentas e para o editor web (`graphics3d.newMaterialGraph()`, nós, ligações e `graph:save(path)`), com a compilação pedida ao servidor de desenvolvimento e erro claro fora do desenvolvimento. Testes: Lua de montar e salvar, CPU da validação, GPU da saída igual ao material equivalente.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-129

- **Title:** Decalques
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Materiais e shaders 3D.

Decalques: decalques projetados por caixa com cor base, normal, ORM e emissão, desvanecer por ângulo e por distância em metros, máscara de camadas e ordem, num atlas de decalques consultado pelos clusters no nível moderno e como geometria projetada recortada nos receptores no portátil, sem z-fighting. Em Lua, componente de nó. Testes: GPU em todas as APIs sem z-fighting nem artefatos temporais, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de decalque, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-130

- **Title:** Efeitos por stencil nos materiais
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Materiais e shaders 3D.

Efeitos por stencil nos materiais: silhuetas através de paredes, contornos por stencil, máscaras de portal e recortes, pelas opções de stencil do material (comparação, referência, operações em falha e em passe) e pelos passes próprios com etiquetas. Testes: GPU em todas as APIs, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-131

- **Title:** Materiais e efeitos de material prontos, feitos pelo contrato de superfície e pelos grafos em…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Materiais e shaders 3D.

Materiais e efeitos de material prontos, feitos pelo contrato de superfície e pelos grafos em `engine/shaders/3d/materials/`, cada um com parâmetros em Lua: dissolver por ruído com borda que brilha, corte por altura e por plano com borda, ver através (silhueta ou recorte em volta do personagem quando algo o cobre, pela coleção de parâmetros de visão), interação que empurra grama e água, vento, holograma (linhas de varredura, fresnel e tremor), escudo de energia com os pontos de impacto, gelo e vidro fosco, superfícies molhadas pela chuva (cor base mais escura, rugosidade mais baixa, poças e respingos guiados pela coleção de parâmetros de cena do clima), os procedurais de xadrez, madeira, mármore, tijolo e pintura metálica com flocos, lava, e os mapas de cores de dados científicos (arco-íris, frio para quente, corpo negro e tons de cinza), listados em `docs/3d/materials.md`. Em Lua, `graphics3d.newMaterial{preset = 'dissolve', ...}`. Testes: GPU de cada um em todas as APIs, Lua, projeto de testes na categoria de materiais.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-132

- **Title:** Arame e coordenadas baricêntricas
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Materiais e shaders 3D.

Arame e coordenadas baricêntricas: modo de arame com linhas suaves de um pixel em todas as APIs, para depuração e para visuais estilizados. Testes: GPU olhada de perto.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-133

- **Title:** Texturas vivas em materiais 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Materiais e shaders 3D.

Texturas vivas em materiais 3D: quadros de `graphics::Video`, render targets e canvases 2D usados como textura de materiais 3D, vídeo de 360 e de 180 graus, mono ou estéreo (lado a lado ou em cima e embaixo), no céu, numa esfera ou nas camadas equirretangulares de XR, e o caminho para que um plugin entregue quadros da câmera do aparelho como textura (os quadros chegam pelos streams de vídeo dos plugins). Testes: GPU, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-134

- **Title:** Luzes em haylen::lighting3d (engine/src/3d/lighting/, Lua haylen.lighting3d, componente de nó)
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Progress:** A linha do renderizador 3D está no `main` até `297e11f33`, e a execução completa 46941708077 passou em todos os jobs. Feito: luzes direcional, pontual, spot, retangular por LTC (G3D-009), hemisférica e ambiente, com sombra e visibilidade por luz. Falta: o contexto `lighting3d` com módulo e componente de nó, luzes de disco, unidades físicas, raio da fonte, cookies, perfis IES, luzes negativas, camadas de luz, neblina volumétrica e as luzes pontuais do glTF.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Luz, sombras e ambiente.

Luzes em `haylen::lighting3d` (`engine/src/3d/lighting/`, Lua `haylen.lighting3d`, componente de nó): direcional, pontual (alcance em metros, com a queda pelo inverso do quadrado até ele, e raio da fonte para a sombra suave e o brilho especular), spot (cones interno e externo), de área retangular e de disco (LTC), hemisférica e ambiente, em unidades físicas (lux, lúmen e candela, cor por temperatura em Kelvin) independentes da exposição, com cookies e texturas projetadas (spot, cubo na pontual e ladrilhada na direcional), perfis IES (asset `.ies` lido como entrada hostil), luzes negativas que tiram luz, camadas de luz, sombra por luz, contribuição na neblina volumétrica, multiplicador especular e desvanecer por distância, mais as luzes pontuais do glTF. Cada luz escreve a sua entrada na `graphics3d::Scene`, como as luzes 2D usam o renderizador 2D, então o `lighting3d` depende do `graphics3d` e nunca o contrário. Testes: GPU de atenuação e direção de sombra em pontual e spot, de luz de área com orientação certa, CPU das unidades, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de luz, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-135

- **Title:** Culling de luzes
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Progress:** A linha do renderizador 3D está no `main` até `297e11f33`, e a execução completa 46941708077 passou em todos os jobs. Feito no nível portátil: grade de froxels 16×9×24 no job system, listas em imagens que toda API lê, até 128 luzes por vista na ordem documentada e o teste de GPU com 128 lâmpadas. Falta: clusters por compute no nível moderno, o teste de 256 luzes em 10×10×10 e a linha `lights-1000` do benchmark.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Luz, sombras e ambiente.

Culling de luzes: clusters em froxels montados em compute no nível moderno, com centenas de luzes por visão, e no portátil listas de clusters montadas na CPU em jobs e enviadas em texturas ou uniforms, ou um limite de luzes por objeto escolhidas pela regra documentada (direcionais primeiro, depois as mais fortes perto da câmera), com o corte registrado nas estatísticas, e cada luz limitada ao retângulo da tela e à faixa de profundidade que o seu volume cobre, para que nenhum pixel fora do alcance pague por ela. Testes: GPU de 256 luzes em 10x10x10 clusters com listas exatas e com a alternativa, benchmark `lights-1000`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-136

- **Title:** Sombras
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Progress:** A linha do renderizador 3D está no `main` até `297e11f33`, e a execução completa 46941708077 passou em todos os jobs. Feito: cascatas do sol ajustadas ao que a vista mostra e sem tremor, sombras de spot e de pontual por faces de cubo, um atlas, PCF por hardware com tenda de 9 amostras e bias pelo plano, sem acne em nenhum ângulo (G3D-004). Falta: a mistura entre cascatas, o alocador do atlas por cobertura, o cache de estáticos, PCSS, VSM e EVSM, sombras coloridas e de misturados, a intensidade por luz e o teste de 100 spots.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Luz, sombras e ambiente.

Sombras: cascatas da direcional de 1 a 4 (divisão prática com lambda, estabilização por encaixe de texel, mistura entre cascatas, distância máxima em metros e desvanecer), sombras de spot em perspectiva, sombras de pontuais em cubo (multiview ou seis passes) ou em duplo paraboloide no nível portátil, um atlas de sombras com alocador em quadtree (tamanho pela cobertura na tela e prioridade, reuso, cache de projetores estáticos que não mudaram), filtragem PCF por comparação de hardware com qualidade como uniform (sem variante de shader), PCSS pelo tamanho da luz, VSM e EVSM com desfoque separável (filtráveis por mips, com o vazamento de luz limitado por parâmetro), viés normal e de inclinação por luz, sombras de materiais recortados e transmissivos (sombra colorida), projetar e receber por malha, malhas só de sombra, sombras de transparentes por hash, a intensidade da sombra por luz, o lado da face que projeta sombra escolhido por material, cáusticas de materiais transmissivos projetadas nos receptores no nível moderno (no portátil, a sombra colorida sem cáusticas, informada como `fallback`), sombras planas projetadas baratas para o nível portátil e cenas simples, e volumes de sombra por stencil para sombras exatas e duras de poucos objetos, medidos antes de entrar. Testes: GPU em todas as APIs de três cascatas com mistura, PCF e PCSS sem vazamentos, atlas com 100 spots sem retângulos sobrepostos, sem tremor ao girar a câmera, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-137

- **Title:** Ambiente e IBL em lighting3d::Environment, por mundo ou por câmera
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Luz, sombras e ambiente.

Ambiente e IBL em `lighting3d::Environment`, por mundo ou por câmera: céu (cor, panorama HDR, cubemap ou céu procedural), luz ambiente (harmônicos esféricos do céu, cor ou gradiente hemisférico), reflexo (cubemap do céu filtrado por rugosidade com GGX em mips na GPU, irradiância em harmônicos esféricos L2 e a LUT da BRDF embutida), intensidade e rotação, o fundo com desfoque, intensidade e rotação próprios e separado da luz do ambiente, e ambientes gerados pela engine sem arquivo (um estúdio com luzes de área para produtos, uma cor sólida e um ambiente de depuração com uma cor por face), a partir de assets `.hdr`, `.exr` ou KTX2 em cubo ou de uma captura da cena. Testes: GPU de desfoque que cresce de forma monotônica com a rugosidade, de esfera de referência sob um ambiente HDR em todas as APIs, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de ambiente, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-138

- **Title:** Sondas de reflexo
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Luz, sombras e ambiente.

Sondas de reflexo: assadas pela ferramenta ou uma vez em tempo de execução e em tempo real (por intervalo, sob pedido ou ao mover, com as faces divididas entre quadros), projeção em caixa com correção de paralaxe, distância de mistura, prioridade, resolução, filtragem por rugosidade na GPU e um array ou atlas de sondas, com a cadeia reflexo de espaço de tela, sonda e céu. Testes: GPU em todas as APIs, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de sonda de reflexo, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-139

- **Title:** Iluminação global difusa
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Luz, sombras e ambiente.

Iluminação global difusa: grades de sondas de luz em harmônicos esféricos L2 (assadas pela ferramenta ou capturadas em tempo de execução) com interpolação suave, lightmaps (UV2 pelo xatlas, o assador `haylen app bake lightmaps` com traçado de caminhos na CPU sobre a BVH de `spatial3d` e redução de ruído, lightmaps direcionais e máscara de sombra para luz mista), sondas para objetos dinâmicos em cenas com lightmap, iluminação global dinâmica por sondas atualizadas por raios na GPU no nível moderno, a amostragem bicúbica dos lightmaps, um assador progressivo na GPU em tempo de execução (que acumula luz e sombra suave em quadros, para conteúdo do usuário e editores dentro do app) a iluminação global por voxels com traçado de cones (um volume voxelizado em compute, com rebotes e emissão) e por campos de distância em cascatas que seguem a câmera em mundos grandes, no nível moderno, e, medido antes de entrar, o primeiro rebote por mapas de sombra refletivos, com a luz assada e ambiente como alternativa explícita no portátil. Testes: CPU do assador e da interpolação (coeficientes limitados), GPU em todas as APIs, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-140

- **Title:** Neblina
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Luz, sombras e ambiente.

Neblina: por distância em metros (linear, exponencial e exponencial ao quadrado), de altura com queda, dispersão do sol e perspectiva aérea, volumes de neblina (caixa e elipsoide com densidade e textura de ruído) e neblina volumétrica em froxels no nível moderno (compute, reprojeção temporal, luzes e sombras espalhando), com a neblina analítica de altura como alternativa explícita no portátil. Testes: GPU com a câmera atravessando neblina e céu (densidade monotônica e neblina zero exata) em todas as APIs, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-141

- **Title:** Céu e atmosfera
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Luz, sombras e ambiente.

Céu e atmosfera: céu físico procedural (espalhamento de Rayleigh e Mie com LUTs de transmitância e de espalhamento múltiplo), discos do sol e da lua, estrelas, ciclo de dia e noite por hora e latitude, céu analítico barato (turbidez, Rayleigh, Mie e posição do sol num só shader) para o nível portátil, céus de panorama, cubemap e gradiente, céu projetado no chão (um panorama HDR com chão a uma altura e um raio, para produtos e cenas pequenas), gancho de céu para materiais de céu próprios, o céu alimentando a IBL (em tempo real ou incremental), camadas de nuvens 2D no portátil e nuvens volumétricas por marcha de raios com mapa de clima no moderno. Testes: GPU de varredura de altura do sol com cor e exposição estáveis em todas as APIs, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-142

- **Title:** Qualidade e orçamentos de luz e sombra
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Luz, sombras e ambiente.

Qualidade e orçamentos de luz e sombra: padrões da seção `rendering` do `haylen.json` (resolução de sombras, cascatas, luzes por objeto, qualidade de filtragem, GI e neblina) com padrões para celular, mudança em tempo de execução por `graphics3d.quality`, e adaptação ao estado térmico e ao tempo de GPU. Testes: CPU, Lua, checagem de 10 minutos em celular registrada.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-143

- **Title:** Árvore de nós 3D em haylen::nodes3d (engine/src/3d/nodes/, Lua haylen.nodes3d)
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Finished:** 2026-11-27
- **Progress:** Pronto na `main` (`16e7d1322`, `d306f6965` e `49f7c186b`): a árvore de nós 3D com `haylen.nodes3d`, os tipos Lua 2D com os nomes `nodetree2d` e `node2d`, e o late update dos plugins depois do update das cenas. O `lookAt` recusa um alvo na posição do próprio nó com uma tolerância fixa, igual em toda máquina. Passou no lote 3 do Linux: cada commit com clang e GCC, e a ponta com os dois sanitizers, o SDK web e o benchmark. O benchmark de 100 mil nós está em `docs/3d/nodes.md`. O `tree.scene` chega com o renderer 3D, que o [KB-076](#kb-076) já cobre.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Cena e nós 3D.

Árvore de nós 3D em `haylen::nodes3d` (`engine/src/3d/nodes/`, Lua `haylen.nodes3d`): `nodes3d::NodeTree`, com o nome da árvore do 2D (`nodes2d::NodeTree`), já que o mundo de `physics3d::World` é outra coisa, com arrays contíguos na ordem da hierarquia, propagação só da subárvore suja, atualização de transformações em paralelo no `core::JobSystem`, `Node` com geração, busca por nome e caminho, pai e troca de pai com recusa de ciclo e opção de manter a transformação de mundo, camadas e máscaras de visibilidade, ligar e desligar, marca de estático (para lotes e assados), herança escolhida da posição, da rotação e da escala do pai (um nó de topo que ignora o pai), culling por nó que se pode desligar, ordem de render por nó, dados livres do app por nó (onde chegam os `extras` do glTF), etiquetas e grupos, clonar uma subárvore com componentes e comportamentos, a `graphics3d::Scene` da árvore (`tree.scene`), que os componentes escrevem em lote a cada quadro, e em Lua a mesma forma do `nodes2d`: `nodes3d.newTree()`, `tree:add(properties)`, `node:add(properties)`, `tree:find(path)`, `node:on(event, listener, {owner = scene})`, propriedades (`node.position`, `node.x`, `node.rotation`, `node.scale`) e `node:destroy()`. Testes: CPU de ciclo recusado com topologia mantida, handle velho recusado, uma mudança funda entre 1000 nós recalculando só a subárvore, 100 mil nós sem alocação por quadro, Lua, benchmark de nós 3D.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-144

- **Title:** Componentes de nós 3D
- **Status:** blocked
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Unblock action:** Quando o passo de cópia estiver na `main`, o stream do nodes3d faz os três componentes em cima dele, sem um segundo jeito de copiar.
- **Blocker:** Os componentes de corpo, agente e obstáculo precisam copiar o próprio estado para um clone, e a API de componentes ainda só copia por JSON. O passo de cópia que um tipo pode trocar está sendo feito pelo stream da animação 3D, para o [KB-157](#kb-157).
- **Blocked from:** doing
- **Progress:** O núcleo está na `main` (`8565d6304`): o registro de tipos, os tipos de componente com fases e metadados de propriedades, os pools em arrays por árvore, o store com clone, save e load, o `Nodes3DPlugin` com `lateUpdate` e modos de processo, a API Lua, os testes e os docs. Faltam os componentes prontos de corpo (physics3d), agente e obstáculo (navigation3d), com `attachTree` em cada módulo e leitores das configurações em JSON. Os outros tipos de componente ficam nos cartões de cada sistema.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Cena e nós 3D.

Componentes de nós 3D: tipos embutidos guardados em arrays (malha, malha com skin, instâncias, luz, câmera, decalque, sonda, ambiente, corpo, personagem, veículo, agente, obstáculo, fonte e ouvinte de áudio, emissor, sprite e texto, GUI no mundo, terreno, grupo de LOD, animador, seguidor de caminho e anexo a osso) e um registro de tipos de componente (`nodes3d::ComponentType` com criar, destruir, fase de atualização, serializar e metadados de propriedades) em que os plugins internos e os plugins C++ registram os seus. Testes: CPU do registro e de um componente de plugin, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-145

- **Title:** Comportamentos em Lua presos a nós
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Cena e nós 3D.

Comportamentos em Lua presos a nós: tabelas com ganchos (`start`, `update`, `fixedUpdate`, `lateUpdate`, `destroy`, eventos de contato, de entrada do ponteiro e de visibilidade) e `properties` declaradas (tipo, padrão, faixa e opções), chamadas em lote por tipo de comportamento uma vez por quadro, com o dono do nó e os mesmos limites de orçamento de execução do resto do Lua. O núcleo tem a interface C++ de comportamento de `nodes3d`, chamada em lote por tipo, e os comportamentos Lua a implementam na camada Lua (`engine/lua/src/3d/nodes/`). Testes: Lua de cada gancho, de destruição no meio do quadro sem chamada para nó morto, benchmark de 10 mil comportamentos.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-146

- **Title:** Cenas e prefabs 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Cena e nós 3D.

Cenas e prefabs 3D: o formato `.scene3d` (JSON com nós, componentes, propriedades e referências a assets), prefabs `.prefab3d` aninhados com sobreposições por instância, instanciação assíncrona com orçamento, gravação em tempo de execução (para editores dentro do app, conteúdo do usuário e o editor web), glTF usável como prefab, saída determinística e ida e volta sem desvio de transformações nem de poses. Testes: CPU de ida e volta e de sobreposições, fuzzer do formato, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-147

- **Title:** Integração com as cenas de hoje (core::Scene)
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Cena e nós 3D.

Integração com as cenas de hoje (`core::Scene`): uma cena Lua cria e possui mundos 3D, carrega modelos no gancho `load` com progresso e atrás da tela de carregamento, desenha no gancho `render` e passa pelos estados de cena (empilhar, cobrir, retomar, desempilhar e descarregar) com tudo o que criou terminando com ela, e as transições de cena funcionam com cenas 3D (as duas renderizadas no efeito de transição). Testes: Lua do ciclo de vida completo, GPU de transição, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-148

- **Title:** Streaming de mundo
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Cena e nós 3D.

Streaming de mundo: células ou regiões carregadas e descarregadas pela distância à câmera em metros, ligadas aos grupos `onDemand` da entrega de conteúdo, instanciação assíncrona com orçamento por quadro, proxies HLOD enquanto uma região carrega e deslocamento da origem junto. Testes: CPU com latência e falhas de rede simuladas, benchmark de mundo grande, amostra de estresse.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-149

- **Title:** Interação com o mundo 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Cena e nós 3D.

Interação com o mundo 3D: `tree:raycast(ray, {layers})` e `tree:pick(camera, x, y, {layers})` contra malhas renderizadas (nó, triângulo, ponto, normal e UV) sem precisar de física, eventos de ponteiro em nós (entrar, sair, pressionar, soltar e arrastar) com a UI sempre na frente, arrastar sobre um plano ou eixo, seleção por retângulo (frustum de seleção), gestos de toque em 3D e as marcas de seleção e hover do glTF. Testes: CPU, Lua, projeto de testes com todos os dispositivos de entrada.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-150

- **Title:** Grafos de comportamento do glTF (KHR_interactivity), lidos em haylen::gltf e executados em nodes3d
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Cena e nós 3D.

Grafos de comportamento do glTF (`KHR_interactivity`), lidos em `haylen::gltf` e executados em `nodes3d`: o grafo de um arquivo, com os seus tipos, variáveis, eventos próprios e declarações, é conferido como entrada hostil na leitura (tipos, ligações, ciclos de fluxo e limites de nós e de variáveis) e roda em C++ na thread do quadro, sem Lua, com todos os nós da especificação: matemática e lógica de cada tipo (escalares, vetores, matrizes e quaternions), fluxo (sequência, ramo, escolha, laços `while` e `for`, `doN`, portão múltiplo, esperar todos, limitar a taxa e o atraso com o seu cancelamento), eventos de início, de cada quadro e próprios (receber e mandar), ponteiros de leitura, escrita e interpolação pelos caminhos do `KHR_animation_pointer`, animações (começar, parar e parar num tempo), variáveis (ler, escrever e interpolar), seleção e hover pelos eventos de `KHR_node_selectability` e `KHR_node_hoverability` e o log de depuração. Cada quadro do grafo tem um limite de operações, e o grafo que o passa para com a frase que nomeia o arquivo e o nó, enquanto o orçamento de execução do desenvolvimento vale também aqui. O app fala com o grafo de um modelo instanciado: em Lua com os nomes de `haylen.events`, `instance:emit(name, values)` e `instance:on(name, listener, {owner = scene})`, e as variáveis por nome em `instance.variables`. Os plugins acrescentam tipos de nó pelo registro de nós que os nós embutidos usam. Testes: CPU de cada nó da especificação, dos modelos de interatividade dos modelos de exemplo oficiais, do laço que passa do limite e de arquivos hostis, fuzzer do grafo, Lua, projeto de testes na categoria de modelos.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-151

- **Title:** Gizmos de transformação em tempo de execução e o gizmo de eixos no canto da visão, que mostra a orientação da…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Cena e nós 3D.

Gizmos de transformação em tempo de execução (mover, girar e escalar, local e mundo, com encaixe em grade e em ângulo) e o gizmo de eixos no canto da visão, que mostra a orientação da câmera e a leva ao eixo tocado, com mouse, toque, gamepad e controles de XR, para editores dentro do app e para o inspetor de depuração, e uma API para que componentes de plugins C++ e Lua desenhem alças próprias. Testes: CPU do arrasto, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-152

- **Title:** Grade de ladrilhos 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Cena e nós 3D.

Grade de ladrilhos 3D: uma biblioteca de malhas posta em células de uma grade 3D com as 24 orientações ortogonais, desenhada em lotes por instâncias, com colisão, material de física e malha de navegação por item, edição em tempo de execução e assado em malhas para lightmaps, em `nodes3d` e Lua. Testes: CPU, GPU, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-153

- **Title:** Inspetor 3D no desenvolvimento
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Cena e nós 3D.

Inspetor 3D no desenvolvimento: o inspetor de depuração mostra a árvore do mundo, os componentes e as propriedades (editáveis no desenvolvimento), um inspetor de malhas e materiais (atributos, contagens, UVs e parâmetros), destaca o selecionado na visão, mostra o grafo de render do quadro e as sobreposições de luzes e sombras, e o contrato do editor web (`Module.haylen.editor`) ganha a inspeção só de leitura do mundo 3D. A janela e o provedor do mundo ficam no núcleo, e os valores de Lua dos componentes chegam ao inspetor pela camada Lua, em `engine/lua/src/debug/`, com os testes de Lua em `engine/lua/tests/debug/`. Testes: CPU do inspetor, checagem do editor web no Chrome.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-154

- **Title:** Caminhos, marcadores e anexos
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Cena e nós 3D.

Caminhos, marcadores e anexos: `Path3D` numa `Spline3D` com seguidor (inclinação, laço e velocidade), marcadores, nós que seguem outro nó ou um osso (posição, rotação e escala escolhidas) e avisos de visibilidade (entrar e sair da tela) para lógica guiada pelo que se vê. Testes: CPU, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de seguidor de caminho, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-155

- **Title:** Interpolação de desenho no passo fixo
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Cena e nós 3D.

Interpolação de desenho no passo fixo: nós movidos pela física ou pelo passo fixo do app desenhados interpolados entre os passos, como o desenho suave do 2D. Testes: CPU, projeto de testes com taxa de quadros variável.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-156

- **Title:** Clipes e trilhas em haylen::animation3d (engine/src/3d/animation/, Lua haylen.animation3d)
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Progress:** Os componentes de nós 3D estão no `main`: a cópia de estado dos tipos de componente em `06141cf95`, o componente animador em `4c13983f7` e o redesenho de um app que só redesenha na mudança enquanto um animador, um tocador de clipes ou um lote de poses se move em `e39799005`, com o lote 8 verde no clang, no GCC, nos dois sanitizers e na web. Faltam os canais do `KHR_animation_pointer`, o skinning na GPU, que espera o renderizador 3D do [KB-076](#kb-076), e as referências do animador aos assets do [KB-146](#kb-146).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Animação 3D.

Clipes e trilhas em `haylen::animation3d` (`engine/src/3d/animation/`, Lua `haylen.animation3d`): trilhas de posição, rotação e escala, pesos de morph, trilhas de número, vetor, quaternion, cor, booleano e texto ou enum (estes por degrau), qualquer propriedade por caminho (parâmetros de material, luz, câmera e propriedades de componentes, como o `KHR_animation_pointer`), eventos em quadros-chave entregues na thread do quadro com dono, interpolação degrau, linear, spline cúbica com as tangentes do glTF e Bézier com as alças de cada chave, amostragem determinística, clipes comprimidos (curvas quantizadas e redução de chaves na preparação de modelos) e clipes criados e editados em C++ e em Lua (recortar um trecho, juntar, reamostrar, otimizar, criar a partir de uma sequência de alvos de morph e tornar aditivo contra uma pose de referência). Testes: CPU de degrau com chaves repetidas, busca linear com pontas exatas, spline cúbica com tempo monotônico, pausa, laço e velocidade negativa sem saltos, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de animador, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-157

- **Title:** Esqueletos e skin
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Progress:** As fixações em ossos e os clones de personagens com skin estão no `main` em `aa027a7eb`, com o lote 8 verde. Faltam o componente de malha com skin e o empacotamento das morphs na GPU, que esperam o renderizador 3D do [KB-076](#kb-076).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Animação 3D.

Esqueletos e skin: ossos com pose de repouso e matrizes de bind inversas, sem limite baixo de ossos (paleta em buffer de storage ou textura, com divisão da malha por paleta no portátil onde os uniforms limitam, ou erro claro), 4 e 8 pesos por vértice, skinning na GPU no shader de vértice e pré-skinning em compute no moderno (para reusar nos passes de sombra), caminho de referência na CPU para testes, quaternion dual opcional e instanciação de malhas com skin para multidões (ossos numa textura compartilhada e tempo por instância), e clonar um modelo com skin com cada malha ligada aos ossos do clone. Testes: CPU do empacotamento dos índices e pesos por vértice (pesos normalizados e índices dentro do esqueleto, com o arquivo que não cumpre recusado com frase clara), CPU e GPU iguais num esqueleto de duas juntas em todas as APIs, mais ossos que a paleta, benchmark de 500 personagens com 64 juntas.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de malha com skin e anexo a um osso, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-158

- **Title:** Alvos de morph
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Progress:** A parte de CPU está na `main` (`b1bc0d93c`): alvos de morph com posição, normal e tangente, pesos animados e por nome e os nomes padrão de expressões faciais, com testes e docs. Falta empacotar os alvos em textura ou storage para a GPU, que espera o renderer 3D do [KB-076](#kb-076).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Animação 3D.

Alvos de morph: posição, normal e tangente, muitos alvos esparsos em textura ou storage, pesos animados e por nome, e os nomes padrão de expressões faciais para ligar o rastreamento de rosto de XR às formas do rosto. Testes: CPU do deslocamento ponderado e dos limites, GPU, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-159

- **Title:** Animador com camadas
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Animação 3D.

Animador com camadas: camadas com peso e máscara de ossos (sobrepor ou somar), transição cruzada com curva, grupos de sincronia, velocidade e sentido com mudança suave ao longo de um tempo, modos de laço (uma vez, mantendo ou não a última pose, repetir e vai e volta), extração de movimento da raiz (para o nó ou para o personagem da física), grupos de animadores controlados juntos, cache de poses, eventos com dono e amostragem em jobs sem Lua. Testes: CPU de transição andar e correr normalizada e sem salto, movimento da raiz com pai escalado, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de animador, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-160

- **Title:** Árvores de mistura e máquinas de estado
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Animação 3D.

Árvores de mistura e máquinas de estado: árvores de mistura com nós de mistura de duas e de três entradas, soma aditiva, disparo único com entrada e saída suaves e filtro de ossos, escala e busca de tempo, transição por índice e subárvores, espaços de mistura 1D e 2D com triangulação, máquina de estados com transições (condições, tempo de saída, transição cruzada, prioridade e ir até um estado pelo caminho do grafo) e submáquinas, num asset `.animgraph` (JSON) feito em código ou no editor. O `animation2d::StateGraph` sai para um contexto comum `haylen::animation` (`engine/include/haylen/animation/` e `engine/src/animation/`, com o binding em `engine/lua/src/animation/`) e serve o 2D e o 3D, com os animadores 2D, o Lua de `haylen.animation2d` e as amostras que o usam passando pelo novo lugar, provado pelos testes 2D de animação e pelas capturas da categoria ANI antes e depois. Testes: CPU, fuzzer do asset, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-161

- **Title:** Redirecionamento de animações
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Animação 3D.

Redirecionamento de animações: um perfil humanoide com os nomes padrão dos ossos, mapa de ossos por esqueleto e redirecionamento de clipes entre esqueletos de poses de repouso e proporções diferentes, com falha definida e clara quando o mapa não cobre o que o clipe usa. Testes: CPU entre dois esqueletos humanoides, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-162

- **Title:** IK e animação procedural como modificadores de esqueleto em pilha depois da animação
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Animação 3D.

IK e animação procedural como modificadores de esqueleto em pilha depois da animação: dois ossos, CCD com limites de juntas, FABRIK, IK por Jacobiano e por spline (colunas, caudas e tentáculos), olhar e mirar, pés no chão por raios da física 3D, mãos até alvos, ossos de mola com colisores (balanço de cabelo e roupa) e restrições (copiar e converter transformação, limitar rotação e velocidade angular e distribuir torção), os modificadores que levam ao esqueleto de um avatar as mãos, o corpo e o rosto rastreados em XR, com o registro de modificadores aberto a plugins C++ e Lua. Testes: CPU de CCD convergindo dentro dos limites e de cada modificador, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-163

- **Title:** Ragdoll e animação física
- **Status:** testing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Animação 3D.

Ragdoll e animação física: ragdoll a partir de um modelo de formas e juntas por osso (física 3D), passagem de animação para ragdoll com mistura, ragdoll com motores que seguem a pose animada e levantar a partir da pose do ragdoll. Testes: CPU de estabilidade, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-164

- **Title:** Linha do tempo de cinema
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Animação 3D.

Linha do tempo de cinema: sequências que juntam clipes, cortes de câmera, áudio, eventos e trilhas de propriedades sobre nós num asset `.timeline` (JSON), com tocar, pausar, buscar e arrastar para ferramentas. Testes: CPU determinística, fuzzer, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-165

- **Title:** Opções de animação na preparação de modelos
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Animação 3D.

Opções de animação na preparação de modelos: no perfil de `models` do `haylen.json`, cortar um clipe longo em clipes nomeados por faixas de tempo, reamostrar, otimizar com erro máximo, assar o movimento da raiz e escolher as trilhas de posição, rotação e escala que ficam no glTF preparado, também para os clipes que a importação traz pelo Blender, como os de FBX e BVH. Testes: CPU de ida e volta dentro do erro, pytest do perfil.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-166

- **Title:** Texturas de animação de vértices
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Animação 3D.

Texturas de animação de vértices: o assador grava as posições e as normais de uma animação (de skin, de morph ou de uma simulação de tecido, fluido ou destruição) numa textura por quadro, e um material a toca no shader de vértice com tempo e velocidade por instância, para multidões e efeitos que custam um draw instanciado sem esqueleto nem física, por `haylen app bake vertex-animation` e pelo `graphics3d` em tempo de execução. Testes: CPU do assado, GPU igual à animação original dentro do erro em todas as APIs, Lua, benchmark.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-167

- **Title:** Física 3D pela Jolt Physics, como dependência fixada no CMake da engine, com o mesmo cuidado da física 2D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Física 3D pela Jolt Physics, como dependência fixada no CMake da engine, com o mesmo cuidado da física 2D: wrapper próprio da Haylen, handles que detectam um mundo destruído, passos no `core::JobSystem`, ganchos de passo em C++ e a API Lua `haylen.physics3d`. A Jolt é o backend embutido atrás do `physics3d::World`, registrado pelo mesmo registro de backends que um plugin usa para pôr outro motor no lugar dela, como diz o item de backends substituíveis da auditoria de extensibilidade do grupo BI. Este item se cumpre pelos itens detalhados abaixo e pela dependência da fase de ferramentas.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-168

- **Title:** Mundo physics3d::World (engine/src/3d/physics/)
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Finished:** 2026-11-26
- **Progress:** No `main` em `ca351b492`. O `physics3d::World` tem a gravidade padrão de `math::Math::kStandardGravity`, os jobs da Jolt sobre o `core::JobSystem`, um alocador temporário declarado, as estatísticas e o `stateHash()`. A Jolt fica atrás do registro de backends, pelo qual um plugin põe outro motor no lugar. O Lua ganha `haylen.physics3d`, e o tipo 2D passa a se chamar `haylen.PhysicsWorld2D`. As verificações passaram no Linux: o GCC e o clang com avisos como erros, 3091 de 3091 testes cada, e os 22 testes da física 3D sob o sanitizer de threads do GCC, com a pilha paralela, depois o formato e o pytest. Falta a execução completa da CI.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Mundo `physics3d::World` (`engine/src/3d/physics/`): configurações de gravidade (9,81 m/s² para −Y por padrão), passo fixo e subpassos, passos de velocidade e posição, sono, remoção aprimorada de arestas internas, distância de contato especulativa, folga de penetração e os limites de corpos, pares e restrições de contato (lidos da seção `physics3d` do `haylen.json` e informados quando estouram, com aviso uma vez), o sistema de jobs da Jolt implementado sobre o `core::JobSystem` (que roda nos pools do Varn, em linha na web e em ports sem threads), o alocador temporário com tamanho declarado, estatísticas e `world:stateHash()` para checar determinismo. Testes: CPU de caixa em repouso estável sobre um plano, mesmo hash em duas execuções, `haylen test --sanitizers thread` com o passo em jobs, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-169

- **Title:** Corpos physics3d::Body
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-26
- **Progress:** No `main` (`0b9139b82`): os corpos 3D com transformações, forças, massa, materiais, ganchos do passo, leitura e escrita em lote por `FloatBuffer` e interpolação. O patch do Jolt (`8df91a1d1`) faz o passo de corpos em movimento não alocar nada, e o teste `SimulationTest.StepsAPileOfMovingBoxesWithoutAllocating` falha sem ele. Passou com clang em cada commit, GCC e o sanitizer de threads no último, o build da web sem avisos e o gate do Mac. A entrada no projeto de testes espera o renderizador 3D, e a execução completa 45824669078 no `main` (`fefb03df5`) dá a prova de todas as plataformas.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Corpos `physics3d::Body`: estático, cinemático e dinâmico, qualidade de movimento discreta ou contínua (CCD por varredura linear), graus de liberdade permitidos (travar eixos, movimento no plano), massa, inércia e centro de massa sobrepostos, amortecimento, fator de gravidade, sono, sensores (incluindo sensores que detectam cinemáticos e estáticos), atrito e restituição com regra de combinação, teleporte, velocidades, forças, impulsos e torques num ponto, e handles com a geração do mundo. Testes: CPU de esfera rápida contra parede fina sem atravessar, de cada propriedade, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-170

- **Title:** Formas
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Progress:** As formas de colisão de todo tipo estão no `main` (`b425cad4c`), com cascos e malhas de dados de malha e de `spatial3d::MeshBvh`, criação assíncrona e o fuzzer `haylen-physics-shape-fuzzer`. Falta a parte do glTF: as extensões `KHR_physics_rigid_bodies` e `KHR_collision_shapes`, formas de malhas de nós e de terreno, e `haylen app bake collision`. Decisões de 30 de novembro: a leitura segue os rascunhos atuais do Khronos, o `KHR_physics_rigid_bodies` com o `KHR_implicit_shapes` (o nome `KHR_collision_shapes` é de um rascunho antigo), num leitor pronto para o array `shapes` do glTF 2.1. A decomposição convexa usa o V-HACD 4 só na ferramenta de conteúdo da máquina do desenvolvedor, nunca nos apps. As formas de terreno esperam o cartão do terreno.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Formas: esfera, caixa, cápsula, cápsula afunilada, cilindro e cilindro afunilado, casco convexo (de pontos ou de malha, com raio convexo), malha de triângulos (estática), heightfield, plano, compostas estática e mutável, escalada e com deslocamento do centro de massa, construídas a partir de malhas de nós e de modelos glTF (`KHR_physics_rigid_bodies` e `KHR_collision_shapes`) e do terreno, com o cozimento de malhas em worker e a decomposição convexa de malhas côncavas dinâmicas feita pelo assador (`haylen app bake collision`), que grava as formas no glTF pelo `KHR_physics_rigid_bodies`. Testes: CPU de cada forma e de uma malha malformada recusada com frase clara, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-171

- **Title:** Camadas de colisão
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Finished:** 2026-11-26
- **Progress:** No `main` (`503911909`): 32 categorias de colisão com máscaras de 32 bits e grupos, os filtros pertencem ao corpo, e `physics3d.categories` fica no `haylen.json`. Passou com clang em cada commit, GCC e o sanitizer de threads no último, o build da web sem avisos e o gate do Mac. A entrada no projeto de testes espera o renderizador 3D, e a execução completa 45824669078 no `main` (`fefb03df5`) dá a prova de todas as plataformas.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Camadas de colisão: as categorias e máscaras no mesmo modelo do `physics2d` (bits de categoria e máscara por forma, mais grupos), com nomes no `haylen.json`, mapeadas para as camadas de objeto e de broadphase da Jolt (estáticos, dinâmicos e sensores separados) e filtros por consulta. Testes: CPU de quem colide com quem, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-172

- **Title:** Restrições
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-26
- **Progress:** No `main` (`fefb03df5`): juntas 3D de todo tipo com motores, molas, limites e quebra, `onJointBreak` e os casos 3D do benchmark. Passou com clang em cada commit, GCC e o sanitizer de threads no último, o build da web sem avisos e o gate do Mac. A entrada no projeto de testes espera o renderizador 3D, e a execução completa 45824669078 no `main` (`fefb03df5`) dá a prova de todas as plataformas.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Restrições: fixa, ponto, distância, dobradiça, deslizante, cone, balanço e torção, seis graus de liberdade, caminho numa spline, engrenagem, cremalheira e polia, com motores (velocidade e posição), molas (frequência e amortecimento ou rigidez), limites, prioridade e quebra por força ou torque com evento. Testes: CPU de limites de dobradiça e de bola sob estresse, quebra entregue uma vez, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-173

- **Title:** Personagem
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-30
- **Progress:** No `main`: os personagens que sobem rampas e degraus, andam em plataformas e empurram corpos em `05321a114`, o corpo do personagem que corpos e consultas encontram em `3f915e4c6` e os personagens rígidos com `world:addRigidCharacter` em `b3cd69163`. O lote 10 e o lote 7 passaram no clang, no GCC, nos dois sanitizers, na web, nos fuzzers da física e no pytest.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Personagem: o controlador virtual cinemático da Jolt (rampas máximas, subir degraus, colar no chão ao descer, empurrar corpos, plataformas móveis com a velocidade herdada, estado do chão, corpo interno opcional e troca de forma recusada quando não cabe, como ao levantar sob um teto baixo) e o personagem de corpo rígido, com colisão entre personagens. Testes: CPU de degraus, rampas, plataforma móvel e teto baixo, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de personagem, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-174

- **Title:** Veículos
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)
- **Progress:** Carros e motos com motor, câmbio, diferenciais e barras estabilizadoras em `world:addWheeledVehicle` estão no `main` em `2352c1742`, com o lote 7 verde. Faltam os veículos de esteira em `world:addTrackedVehicle`, os barcos que boiam na água 3D do [KB-178](#kb-178) em `world:addBoat` e o componente de veículo dos nós 3D, que uma sessão nova pega pelo arquivo de estado do stream. Os veículos de esteira estão em rascunho no branch `stream/physics3d`, seguidos dos barcos. O componente de veículo dos nós 3D espera o componente de corpo do [KB-144](#kb-144), que o [KB-357](#kb-357) constrói no modelo comum de nós.

#### Description

Etapa: Física 3D com Jolt.

Veículos: com rodas (carro e moto, com motor, câmbio, diferenciais, barras estabilizadoras e suspensão por roda) e de esteiras, pela restrição de veículo da Jolt, mais o ajudante de flutuação para barcos sobre a água 3D. Testes: CPU de aceleração, frenagem e curva estáveis, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de veículo, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-175

- **Title:** Corpos moles
- **Status:** testing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Corpos moles: tecido e volumes a partir de uma malha, vértices presos, pressão, rigidez, colisão com corpos rígidos, a malha de render atualizada pela simulação e restrições de skin para roupas em personagens. Testes: CPU de estabilidade, GPU da malha deformada, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

Vento sobre corpos moles: o campo de força de vento de `physics3d.newForceField` (`kind = 'wind'`, KB-178) hoje age só em corpos rígidos; com os corpos moles ele passa a empurrar cada vértice pela área que a malha mostra ao vento e pela diferença entre a velocidade do ar e a do vértice, no passo em C++, sem chamada Lua por corpo.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-176

- **Title:** Consultas
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-30
- **Progress:** No `main` em `f496a0765`: ray casts, shape casts, consultas de sobreposição, lotes de raios e casts que repetem a cada passo, com `world:addRaycast` e `world:addShapeCast`, e o lote 10 passou nos 12 commits da revisão do vocabulário da física 3D com clang e GCC, no ASan, na web, nos fuzzers e no pytest, e o sanitizer de threads passou com o GCC no lote 8.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Consultas: raio (o mais próximo, todos e qualquer um), forma lançada, sobreposição de forma, ponto e caixa, colisão de forma e consultas de broadphase, com filtros de camadas e corpos ignorados, componentes de nó de raio e de forma lançada que consultam a cada passo e publicam o acerto (ponto, normal, corpo e distância) sem chamada Lua por quadro, uma API em lote com data view para muitas consultas num quadro e uma versão assíncrona com promise para lotes pesados. Testes: CPU de precisão do raio e de cada consulta, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-177

- **Title:** Eventos de contato
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-30
- **Progress:** No `main` em `c0ac005c1`: contatos, sensores, sono e os impulsos do solver, com o atrito por contato, que é como o Jolt o resolve, e todo evento do mundo por `world:on`. Também o lote 10 passou nos 12 commits da revisão do vocabulário da física 3D com clang e GCC, no ASan, na web, nos fuzzers e no pytest, e o sanitizer de threads passou com o GCC no lote 8.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Eventos de contato: contato iniciado, mantido e removido, entrada e saída de sensores, ativação e sono, e quebra de restrições, gravados durante o passo nas threads da Jolt e entregues em lote na thread do quadro depois do passo (nunca chamando Lua de um worker), com máscara de eventos por corpo, e os ouvintes de contato em C++ para plugins (validar e mudar atrito e restituição de um contato) documentados como rodando nas threads da física. Testes: CPU de sensor com entrada e saída exatamente uma vez, Lua de eventos em lote, `--sanitizers thread`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-178

- **Title:** Ganchos de passo e ajudantes em C++
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-30
- **Progress:** No `main` em `a92003552`: ganchos de passo em Lua, campos de força, água, explosões e o puxador que agem em C++ a cada passo, com o lote 10 passou nos 12 commits da revisão do vocabulário da física 3D com clang e GCC, no ASan, na web, nos fuzzers e no pytest, e o sanitizer de threads passou com o GCC no lote 8.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Ganchos de passo e ajudantes em C++: `world:addStepHook` antes e depois do passo, como no 2D, e os ajudantes que agem a cada passo em C++ (campos de força, áreas que mudam a gravidade de forma direcional ou para um ponto, amortecimento por área, explosões, flutuação, vento sobre corpos moles e arrasto por ponteiro), nunca uma chamada Lua por corpo. Testes: CPU, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-179

- **Title:** Ligação entre física e nós 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Ligação entre física e nós 3D: componente de corpo num nó com a direção da sincronia escolhida (o nó segue o corpo ou o corpo segue o nó), a interpolação de desenho do item de interpolação no passo fixo, deslocamento da origem levado ao mundo da Jolt e desenho de depuração pela renderização de depuração da Jolt ligada aos desenhos 3D da engine só quando os desenhos de depuração estão ligados. Testes: CPU, GPU do desenho de depuração, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-180

- **Title:** Gravar e restaurar o estado do mundo para rollback em rede, repetição e testes, com o hash de estado
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Gravar e restaurar o estado do mundo (pelo gravador de estado da Jolt) para rollback em rede, repetição e testes, com o hash de estado. Testes: CPU de gravar, avançar, restaurar e chegar ao mesmo hash, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-181

- **Title:** Fratura 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Fratura 3D: malhas pré-fraturadas por Voronoi pelo assador (`haylen app bake fracture`, que grava os pedaços no glTF) e corpos convexos cortados por um plano no ponto do impacto em tempo de execução, trocadas por corpos ao quebrar com a energia do impacto, com limite de pedaços e limpeza por tempo. Testes: CPU, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-182

- **Title:** Guia docs/3d/physics.md com os problemas comuns da física 3D e a solução de cada um, e um teste do projeto de…
- **Status:** todo
- **Type:** docs
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Física 3D com Jolt.

Guia `docs/3d/physics.md` com os problemas comuns da física 3D e a solução de cada um (atravessar paredes, enganchar em arestas internas de malhas e de terreno, pilhas que tremem, juntas que esticam, personagens em rampas e degraus, plataformas móveis, rotação rápida, corpos pequenos demais e grandes demais, escala e unidades), e um teste do projeto de testes que mostra cada problema e a solução lado a lado, como o `AGENTS.md` pede da física.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-183

- **Title:** Malha de navegação 3D em haylen::navigation3d pela Recast e Detour
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-26
- **Progress:** No `main` (`5f0203813`, com o rename dos tipos 2D em `7cbd75119`): a Recast e a Detour v1.6.0 compiladas como `haylen-recast`, o bake em tiles no sistema de jobs a partir de malhas, formas, terrenos e volumes, com tipos de área, custos e filtros, e o arquivo `.navmesh` lido como dado hostil, com o `PolygonValidator` e o fuzzer. O fuzzer achou quatro defeitos do Detour, corrigidos no patch `detour-tile-cache-vertex-removal.patch` e no validador, cada um com o seu teste. Passou com GCC e clang com o sanitizer de endereços em clones novos (3307 testes), nos doze fuzzers e mais 15 minutos do fuzzer da navmesh, e no build da web. A próxima execução completa do `main` dá a prova de todas as plataformas. Ficam para depois o comando `haylen app bake navmesh` e a ferramenta `haylen-navmesh`, que esperavam o glTF.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Navegação 3D e consultas espaciais.

Malha de navegação 3D em `haylen::navigation3d` (`engine/src/3d/navigation/`, Lua `haylen.navigation3d`) pela Recast e Detour: assar a partir de malhas de nós, formas da física e terreno num worker (nunca no quadro), com altura, raio, subida e rampa máximas do agente e tamanho e altura de célula (em metros, a rampa em radianos), regiões e partição escolhidas, malha em ladrilhos com reconstrução de um ladrilho em tempo de execução, o asset `.navmesh` assado pela ferramenta (`haylen app bake navmesh`), tipos de área com custos e filtros de consulta. Testes: CPU de corredor estreito com rota ou "bloqueado" explícito, degraus, ladrilho ausente, fuzzer do asset, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-184

- **Title:** Obstáculos e ligações
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Finished:** 2026-11-26
- **Progress:** No `main` (`5f0203813`): obstáculos de cilindro e de caixa que refazem só o tile deles, e ligações de pulo, escada e teletransporte com eventos de entrada. Passou com GCC e clang com o sanitizer de endereços em clones novos (3307 testes), nos doze fuzzers e mais 15 minutos do fuzzer da navmesh, e no build da web. A próxima execução completa do `main` dá a prova de todas as plataformas.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Navegação 3D e consultas espaciais.

Obstáculos e ligações: obstáculos dinâmicos (cilindro e caixa) pelo cache de ladrilhos, que recortam a malha e fazem os agentes mudarem de rota, e ligações fora da malha (pulo, escada e teleporte) com custo e direção. Testes: CPU de obstáculo que se move com ladrilho refeito e agentes desviando, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-185

- **Title:** Consultas e agentes
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-26
- **Progress:** No `main` (`5f0203813`): consultas de caminho reto, parcial, ponto mais perto, raio, parede e ponto aleatório por área, e uma multidão com desvio e acesso em lote por `FloatBuffer`. Medido em 16 threads: bake em 116 ms, caminho em 0,07 ms, obstáculo movido em 0,65 ms e 2000 agentes em 3,9 ms no sistema de jobs contra 9,3 ms numa thread. Passou com GCC e clang com o sanitizer de endereços em clones novos (3307 testes), nos doze fuzzers e mais 15 minutos do fuzzer da navmesh, e no build da web. A próxima execução completa do `main` dá a prova de todas as plataformas. Os agentes como componentes de nó esperam o KB-143.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Navegação 3D e consultas espaciais.

Consultas e agentes: caminho reto com funil, caminhos parciais, ponto mais próximo, raio sobre a malha, pontos aleatórios, e multidão com evitação entre agentes no plano da malha e em 3D para os que voam e nadam, agentes como componente de nó com suavização e alvo, e a ligação com o personagem da física 3D. Testes: CPU de 1000 agentes sem travar e com memória limitada, estabilidade do caminho, Lua, benchmark de multidão.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-186

- **Title:** Navegação no espaço para agentes que voam e nadam
- **Status:** testing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Progress:** No `main` em `a50efd44d`: o `NavVolume3D` assa o espaço aberto numa octree esparsa de voxels, em 64 partes no sistema de tarefas, e o `VolumeSearch3D` acha caminhos com A* e corta os cantos que uma linha reta pula, sem alocar numa busca repetida. Áreas com nome, como `water`, deixam o peixe na água e o pássaro fora dela pelos filtros. Lua `navigation3d.buildVolume` e `buildVolumeAsync`, guia, referência, benchmark e o teste NAV-001 do projeto de testes. O lote 17 passou cada commit com clang e GCC, os dois sanitizers e o projeto de testes, e o Mac da nuvem passou os 3633 testes. Falta a matriz completa do `main`.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Navegação 3D e consultas espaciais.

Navegação no espaço para agentes que voam e nadam: busca A* sobre uma octree esparsa de voxels livres, com suavização. Testes: CPU, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-187

- **Title:** Grafos de caminhos genéricos em 3D para apps que montam suas próprias redes, como as faixas do trânsito de…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Navegação 3D e consultas espaciais.

Grafos de caminhos genéricos em 3D (A* e Dijkstra sobre nós com posições 3D e custos) para apps que montam suas próprias redes, como as faixas do trânsito de uma cidade. Testes: CPU, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-188

- **Title:** Sentidos da IA
- **Status:** testing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Progress:** No `main` em `d4315e581`: `ai::Perception` com memória que esquece, eventos `perceived`, `lost` e `forgotten`, e os sentidos de visão e audição da física 2D e 3D (cone com alcance e oclusão, ruído que se apaga com a distância e atrás de paredes), com as buscas no sistema de tarefas e mil visões que passo a passo não alocam. Lua, guias, referências e o teste NAV-002. Os mesmos lotes passaram. Falta a matriz completa do `main`.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Navegação 3D e consultas espaciais.

Sentidos da IA: a memória de estímulos em `ai::Perception` (no contexto comum `haylen::ai`, ao lado das árvores de comportamento e da máquina de estados, com o que foi percebido, onde, quando e com que força, e o esquecimento por tempo) e os sentidos de cada dimensão, que só a física da dimensão sabe medir: a visão (cone em radianos, alcance em metros e linha de visada por raios da física em lote por passo, nunca uma chamada Lua por agente) e a audição (eventos de som com alcance em metros, bloqueados pela oclusão do áudio 3D quando o app pede) como componentes de `physics3d` e de `physics2d` que publicam na percepção do agente, com o desenho de depuração dos cones. Em Lua, `ai.newPerception(options)`, `physics3d.newSight(body, {angle, range})` e `physics3d.newHearing(body, {range})`, com `perception:on('perceived', listener, {owner = scene})`. Testes: CPU de visada bloqueada e livre, de som fora do alcance e de esquecimento, Lua, benchmark de mil agentes, projeto de testes na categoria NAV.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-189

- **Title:** Desenho de depuração da navegação pelos desenhos 3D, e o guia docs/3d/navigation.md
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Navegação 3D e consultas espaciais.

Desenho de depuração da navegação (malha, ladrilhos, caminhos e agentes) pelos desenhos 3D, e o guia `docs/3d/navigation.md`. Testes: GPU.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-190

- **Title:** Estruturas espaciais em haylen::spatial3d (engine/src/3d/spatial/, Lua haylen.spatial3d)
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-26
- **Progress:** No `main` em `6a54df4b2`, com os tempos dos benchmarks no guia em `3534589f3`. As estruturas `AabbTree`, `Bvh`, `Octree`, `HashGrid`, `KdTree`, `MeshBvh` e `GridRay` têm as mesmas consultas e o lote em `FloatBuffer`, e uma consulta repetida não aloca. O Lua ganha `haylen.spatial3d`, com os tipos `HashGrid3D`, `AabbTree3D` e `KdTree3D`, e os do 2D passam a se chamar `HashGrid2D`, `AabbTree2D` e `KdTree2D`. As verificações passaram: os testes da engine e de GPU do Metal no Mac, o GCC e o clang no Linux com todos os alvos, o formato e o pytest. Falta a execução completa da CI.
  - `AabbTree`, dinâmica;
  - `Bvh`, por SAH, com `refit`;
  - `Octree`, solta;
  - `HashGrid`;
  - `KdTree`;
  - `MeshBvh`, de triângulos, com raios exatos e o ponto mais próximo;
  - `GridRay`, o percurso de voxels.

Todas têm as mesmas consultas, por caixa, esfera, ponto, frustum conservador, raio e vizinhos mais próximos, e atualizações em lote. Uma consulta repetida não aloca nada, e cada estrutura é testada contra a força bruta com entradas hostis. O Lua ganha `haylen.spatial3d`, com lotes num `FloatBuffer` e tabelas de resultado reaproveitadas.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Navegação 3D e consultas espaciais.

Estruturas espaciais em `haylen::spatial3d` (`engine/src/3d/spatial/`, Lua `haylen.spatial3d`): BVH estática e árvore de caixas dinâmica, octree, grade por hash, k-d tree, BVH de triângulos de uma malha para raios exatos, consultas de frustum, esfera e caixa, ponto mais próximo e varredura de raio em voxels (DDA 3D). Testes: CPU de cada estrutura contra força bruta, Lua, benchmark.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-191

- **Title:** Posição 3D no mixer (audio::Mixer)
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Áudio 3D.

Posição 3D no mixer (`audio::Mixer`): vozes com posição e velocidade `Vec3`, ouvinte com posição e orientação (da câmera, de um nó ou da cabeça em XR), os modelos de atenuação de hoje em 3D (linear, inverso e exponencial, com as distâncias de referência e máxima em metros e o fator de queda), cones (ângulos interno e externo, ganho e filtro de fora), Doppler 3D (o ouvinte 3D mede em metros, com a velocidade do som padrão de 343 m/s, e o 2D guarda a escala de unidades por metro que tem hoje), absorção do ar por distância, a voz de um vídeo ou de um stream de áudio de um plugin também posicional, e saída estéreo ou multicanal onde o aparelho tem, com o 2D de hoje passando pelo mesmo caminho no plano: `audio.setPosition(voice, x, y)` e `audio.setListener(x, y)` continuam iguais, ganham a forma com `z`, e os testes de áudio 2D e a categoria AUD provam o mesmo som antes e depois. Em Lua, as opções 3D das vozes em `haylen.audio` e as fontes e o ouvinte como componentes de nós 3D. Testes: CPU de azimute e distância (canal, atenuação e latência), de ouvido esquerdo e direito, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de fonte de som e ouvinte, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-192

- **Title:** Áudio binaural (HRTF) para fones e XR,
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Áudio 3D.

Áudio binaural (HRTF) para fones e XR,: um espacializador do mixer que convolui cada voz posicional com as respostas de cabeça de um conjunto de domínio público, guardado com a sua licença no repositório, interpoladas entre as direções medidas e trocadas sem estalo quando a fonte se move, por convolução particionada por FFT nas threads do mixer, com um limite de vozes binaurais (as mais altas, e as outras pelo pan comum) e o campo próximo, igual em todas as plataformas. O app o liga por voz ou por barramento (`spatializer = 'hrtf'` ou `'panning'`) ou pela saída, que a engine liga quando a sessão de áudio informa fones (a rota do `AVAudioSession` nas plataformas Apple e os dispositivos do `AudioManager` no Android, com `unknown` onde a plataforma não informa, como a web). Testes: CPU com respostas de referência (o atraso e a diferença de nível entre os ouvidos pela direção, sem estalo ao mover e sem NaN), Lua, checagem com fones registrada.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-193

- **Title:** Oclusão e ambiente acústico
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Áudio 3D.

Oclusão e ambiente acústico: obstrução e oclusão por raios da física 3D em lote por quadro (ganho e passa-baixa), zonas de reverberação (áreas que mandam a voz a barramentos com reverb e envios), roteamento de barramento por área e reflexões iniciais opcionais. Testes: CPU, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-194

- **Title:** Ciclo de vida do áudio 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Áudio 3D.

Ciclo de vida do áudio 3D: fontes pausam e voltam nas interrupções da sessão de áudio, o ouvinte de XR segue a pose prevista sem atraso perceptível, e fontes destruídas com o nó param sem estalo. Testes: CPU com o host headless, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de fonte de som e ouvinte, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-195

- **Title:** Análise do áudio
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Áudio 3D.

Análise do áudio: `audio::Analyzer` sobre uma voz, um barramento ou a saída, com o espectro de frequências (FFT com janela e suavização) e a forma de onda calculados no mixer e lidos sem esperar na thread do quadro, para visualizações e efeitos que reagem ao som em 2D e em 3D. Em Lua, como os barramentos de `haylen.audio` são nomes, `audio.newAnalyzer({bus = 'music', size = 1024})` (ou `{voice = voice}`, ou sem fonte para a saída), com `analyzer:frequencies(view)` e `analyzer:waveform(view)` em data views. Testes: CPU com um seno de frequência conhecida no bin certo e um silêncio sem NaN, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-196

- **Title:** Partículas 3D na CPU em haylen::particles3d (engine/src/3d/particles/, Lua haylen.particles3d)
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Partículas e efeitos 3D.

Partículas 3D na CPU em `haylen::particles3d` (`engine/src/3d/particles/`, Lua `haylen.particles3d`): estrutura de arrays em blocos simulados em jobs como no 2D, emissores (ponto, esfera, hemisfério, caixa, cone, anel, superfície e volume de malha, malha com skin e arestas), módulos ao longo da vida (velocidade, aceleração, arrasto, gravidade, turbulência por ruído 3D, órbita e radial, curvas de tamanho, cor e rotação, quadros de flipbook e herança da velocidade do emissor), modos de desenho (billboard, esticado pela velocidade, horizontal, vertical, malhas e fitas), ordenação, partículas suaves (desvanecer na profundidade), partículas iluminadas pelas sondas, colisão (raios da física 3D em lote, planos, profundidade da cena no moderno e heightfield), subemissores (no nascimento, na morte e na colisão), rajadas, espaço local ou de mundo, aquecimento e sementes determinísticas, observadores com condições (idade, velocidade, colisão, contagem, tempo e distância em metros) e ações (emitir, mudar um módulo, tocar um som ou mandar um evento entregue em lote ao Lua uma vez por quadro), num asset `.particles3d` (JSON). Testes: CPU determinística sem NaN, fuzzer do asset, GPU do desenho em todas as APIs, Lua, benchmark, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de emissor de partículas, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-197

- **Title:** Partículas na GPU no nível moderno
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Partículas e efeitos 3D.

Partículas na GPU no nível moderno: a mesma descrição simulada em compute, com milhões de partículas, colisão com a profundidade e com campos de distância, atratores e campos vetoriais em texturas 3D, fluidos por partículas (SPH e MPM em compute, com a superfície desenhada por campos de distância ou em espaço de tela), tecido só visual por posições e restrições em compute, e no WebGL2 e no OpenGL ES 3.0 a simulação por texturas do nível portátil onde os alvos float existem, ou o caminho da CPU com o estado degradado informado onde não. Testes: GPU determinística sem NaN, alternativa no WebGL2 visivelmente equivalente com o estado degradado, benchmark.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-198

- **Title:** Rastros e fitas 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Partículas e efeitos 3D.

Rastros e fitas 3D: componente de rastro com curva de largura, gradiente de cor, vida, textura ladrilhada ou esticada e orientação para a câmera ou alinhada. Testes: GPU, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-199

- **Title:** Água
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Partículas e efeitos 3D.

Água: superfície com ondas de Gerstner no portátil e por FFT em compute no moderno, normais animadas, cor por absorção na profundidade, espuma na margem e nas cristas, refração com cópia da cena, reflexos (planar, espaço de tela ou sonda), cáusticas, neblina e pós debaixo d'água com a câmera atravessando a superfície, ajudante de flutuação da física 3D, volumes que excluem a água (dentro de cascos), mapa de esteiras e mapas de fluxo para rios e correntes, com o comprimento e a altura das ondas em metros. Testes: GPU com a câmera dentro e fora da água sem artefatos em todas as APIs, CPU da flutuação, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-200

- **Title:** Terreno em haylen::terrain3d (engine/src/3d/terrain/, Lua haylen.terrain3d)
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Partículas e efeitos 3D.

Terreno em `haylen::terrain3d` (`engine/src/3d/terrain/`, Lua `haylen.terrain3d`): heightmap de 16 bits ou float com tamanho e altura em metros, LOD por quadtree contínua com transição sem trincas entre níveis, camadas de pintura num array de texturas com mistura por altura, triplanar em encostas, repetição dupla por distância e ladrilhamento estocástico contra a repetição, buracos, consultas de altura e normal, heightfield da física 3D, fonte para a navegação 3D, ladrilhos em streaming para mundos grandes, edição em tempo de execução por pincéis (subir, baixar, suavizar, nivelar e pintar) com dados para desfazer, e camadas de detalhe e de vegetação por mapas de densidade, desenhadas pelo item de vegetação com vento, LOD, desvanecer por distância e sombras. Testes: CPU das consultas, GPU sem trincas entre ladrilhos de LOD diferentes em todas as APIs, Lua, benchmark, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

Este cartão traz também o componente de nós 3D de terreno, registrado pela API de tipos de componente do KB-144 (`nodes3d::ComponentType`), com as mesmas palavras das opções da API do subsistema.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-201

- **Title:** Vegetação e vento
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Partículas e efeitos 3D.

Vegetação e vento: grama e folhagem instanciadas (culling na GPU no moderno e na CPU no portátil), o vento como coleção de parâmetros de cena (balanço com rajadas nos shaders), plantas que se curvam com personagens próximos e árvores procedurais com impostores de longe. Testes: GPU, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-202

- **Title:** Geração procedural 3D em haylen::procedural3d (engine/src/3d/procedural/, Lua haylen.procedural3d)
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Partículas e efeitos 3D.

Geração procedural 3D em `haylen::procedural3d` (`engine/src/3d/procedural/`, Lua `haylen.procedural3d`): marching cubes e surface nets sobre campos de distância (também metaballs que se movem a cada quadro, em jobs na CPU e em compute no moderno), voxels em blocos com malha gulosa (mundos de blocos editáveis), operações booleanas de CSG em tempo de execução e assadas (pela biblioteca de CSG que a fase de dependências escolher), árvores por sistemas L e colonização de espaço, espalhar objetos em superfícies e terrenos por densidade com Poisson, colapso de função de onda em 3D (a partir do do 2D), erosão hidráulica e térmica de heightmaps, texturas procedurais 2D e 3D (ruído sem costura, gradientes e normal maps a partir de alturas) na CPU e na GPU, e quarteirões de cidade por regras (lotes, extrusão de plantas e telhados). Testes: CPU determinística de cada gerador, GPU de malhas geradas, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-203

- **Title:** Splats gaussianos
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Partículas e efeitos 3D.

Splats gaussianos: lidos do glTF com `KHR_gaussian_splatting`, desenho com ordenação (radix sort na GPU no moderno e ordenação em jobs na CPU no portátil), harmônicos esféricos até o grau 3, culling e compressão. Testes: GPU de composição ordenada e culling em todas as APIs, CPU da ordenação, benchmark.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-204

- **Title:** Nuvens de pontos e volumes
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Partículas e efeitos 3D.

Nuvens de pontos e volumes: nuvens de pontos grandes lidas do glTF com primitivas de pontos, e as nuvens que o Blender importa, como PLY, convertidas para ele pela importação, com LOD em octree e streaming e sombreamento por realce de bordas da profundidade, efeitos volumétricos animados (fogo, fumaça e nuvens locais por ruído 3D e marcha de raios, iluminados pelas luzes e sombras), e volumes em texturas 3D (KTX2 de volume) por marcha de raios com funções de transferência e cortes (dados científicos e médicos), com o volume vazio tratado. Testes: GPU de alfa certo com volume vazio e com função de transferência, CPU, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-205

- **Title:** Núcleo de XR em haylen::xr (engine/include/haylen/xr/, engine/src/xr/, Lua haylen.xr)
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: XR e espacial.

Núcleo de XR em `haylen::xr` (`engine/include/haylen/xr/`, `engine/src/xr/`, Lua `haylen.xr`): disponibilidade assíncrona no vocabulário de estados (`xr.sessionSupport(mode)` devolve uma promise com `granted`, `prompt`, `denied` ou `unsupported`, o vocabulário de `platform::SystemAnswer`), pedido de sessão assíncrono com dono (`xr.requestSession{mode = 'immersiveVr' | 'immersiveAr' | 'inline', required = {...}, optional = {...}, owner = scene}`), estados da sessão (`'idle'`, `'ready'`, `'running'`, `'visible'`, `'focused'`, `'stopping'`, `'lost'` e `'ended'`) lidos em `session.state` e avisados pelo evento `xrSessionStateChanged` do vocabulário do ciclo de vida, espaços de referência em metros (local, local no chão, palco, sem limite e visor), tempo de exibição previsto, configuração das visões (pose por olho, campo de visão assimétrico, resolução recomendada e escala), taxas de quadro do runtime (listar e escolher), e o laço de quadros guiado pelo runtime de XR em vez da atualização da tela. A engine define o ponto de extensão `xr::Runtime` (que os runtimes embutidos e os plugins implementam) e o `xr::TestRuntime` headless para os testes. Onde não há runtime de XR, que é uma lacuna da plataforma e não trabalho que falta, `xr.sessionSupport` responde `unsupported` com o motivo: o macOS e o Mac Catalyst (sem runtime OpenXR nem Compositor Services), o tvOS, o iOS e o iPadOS fora do AR de celular de um plugin, o Android sem runtime OpenXR instalado e o navegador sem `navigator.xr` ou fora de um contexto seguro, enquanto o modo `inline` roda em toda plataforma com janela e o runtime de desenvolvimento roda nos desktops. Testes: CPU da máquina de estados, do uso da pose prevista (nunca uma pose de um quadro atrás) e de nada vazado ao sair do foco, ir ao fundo e encerrar, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-206

- **Title:** Renderização de XR
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: XR e espacial.

Renderização de XR: as visões estéreo passam pelo grafo de render para as imagens do runtime (texturas externas), em multiview num pass onde existe ou um pass por olho, com renderização foveada (fixa pelas extensões do runtime, pela taxa de sombreamento variável onde a API tem e pelos mapas de taxa de rasterização do Metal no visionOS), envio da profundidade para a reprojeção, atualização tardia da pose da cabeça antes do envio onde o runtime permite, escala de resolução, espelho da visão na janela do desktop, camadas de composição (quadrado, cilindro, equirretangular e cubo para UI, vídeo e céus nítidos) e estatísticas de tempo do quadro de XR, sem leitura de volta na CPU. Testes: GPU com o runtime de teste em todas as APIs (duas visões certas, imagens externas liberadas), NullDevice.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-207

- **Title:** Entrada de XR
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: XR e espacial.

Entrada de XR: controles como dispositivos de entrada do mapa de ações (poses de empunhadura e de mira, botões, gatilhos, sticks e estados de toque), os conjuntos de ações do OpenXR gerados do mapa de ações do app com os perfis de interação, vibração dos controles, o modelo do controle que o runtime entrega onde tem (os modelos de render do OpenXR, em GLB) com botões, gatilhos e sticks animados pelo estado, e um modelo genérico feito para o projeto onde não, ponteiro por raio (laser) para GUIs no mundo e objetos 3D, e no visionOS os eventos espaciais de toque do sistema (o olhar nunca chega ao app, só o raio do toque). Testes: CPU com o runtime de teste, incluindo controle ausente, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-208

- **Title:** Runtime OpenXR
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: XR e espacial.

Runtime OpenXR: o loader do OpenXR como dependência, a instância com as extensões consultadas, os requisitos gráficos lidos antes de criar o `gpu::Device` (a camada de plataforma cria o dispositivo pelo adaptador que o runtime pede), sessão, swapchains, ações e ciclo de vida, no Windows (Direct3D 11, Direct3D 12, Vulkan e OpenGL), no Linux (Vulkan e OpenGL) e no Android XR (Vulkan, e OpenGL ES onde o runtime oferece), com o ciclo de vida do GameActivity no Android. Testes: CPU com o runtime de teste, checagem em hardware pelo protocolo de XR (registrada como não executada sem hardware), documentado em `docs/xr/openxr.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-209

- **Title:** Runtime do visionOS pelos Compositor Services
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: XR e espacial.

Runtime do visionOS pelos Compositor Services: um espaço imersivo com `CompositorLayer` aberto a partir do app em janela de hoje (pela ponte de cenas SwiftUI que o UIKit oferece, com a versão mínima do visionOS que ela exige conferida e documentada só para apps com XR), quadros do `LayerRenderer` (próximo quadro, tempo previsto, drawables por visão e profundidade) no dispositivo Metal do compositor, pose da cabeça pelo rastreamento de mundo, estados rodando, pausado e invalidado tratados sem travar, entrada por eventos espaciais e renderização foveada. Testes: UI tests no simulador do visionOS (que roda espaços imersivos) com capturas, checagem em aparelho pelo protocolo de XR.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-210

- **Title:** Runtime WebXR
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: XR e espacial.

Runtime WebXR: o lado da página do runtime web (`haylen-page.js`) cuida de `navigator.xr`, do contexto seguro, da política de permissões, do pedido de sessão dentro de um gesto da pessoa (como o navegador exige), da camada WebGL com contexto compatível com XR ou da ligação WebGPU de XR onde o navegador oferece, das poses de cada `XRFrame` levadas ao WebAssembly e das fontes de entrada (eventos de seleção e de aperto e o mapeamento padrão de gamepad de XR). No modo Worker da web, o WebXR não existe nos workers, então a sessão responde `unsupported` com o motivo. Testes: verificação da página no Chrome com um `navigator.xr` falso, checagem em navegador e headset pelo protocolo de XR.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-211

- **Title:** AR de celular por plugin
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: XR e espacial.

AR de celular por plugin: ARKit no iOS e iPadOS e ARCore no Android ficam em plugins nativos do repositório irmão de plugins que implementam `xr::Runtime` (sessão `immersiveAr` no celular) e são donos da permissão da câmera, e a engine dá o contrato e a composição: textura da câmera no fundo, pose do mundo, estimativa de luz alimentando o ambiente, planos, teste de acerto, âncoras e oclusão por profundidade. O plugin de demonstração do projeto de testes traz um runtime de teste que prova o ponto de extensão em todas as plataformas. Testes: CPU e Lua com o runtime do plugin de demonstração, documentado em `docs/xr/runtimes.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-212

- **Title:** Recursos de XR protegidos por permissão pelo ponto de extensão xr::Extension, que plugins implementam para…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: XR e espacial.

Recursos de XR protegidos por permissão pelo ponto de extensão `xr::Extension`, que plugins implementam para pedir extensões e recursos ao runtime, encadear suas estruturas na sessão e publicar dados: rastreamento de mãos (juntas e pinça), olhar (com consentimento), rosto (formas que ligam aos morphs), corpo, câmera de passthrough, planos e malhas do ambiente, âncoras persistentes e compartilhadas, rastreamento de imagens e marcadores e oclusão por profundidade, cada um com a permissão do plugin pelo contrato de permissões, e na web pela parte web do plugin, que pede os recursos opcionais da sessão do WebXR (teste de acerto, âncoras, planos, malhas, estimativa de luz, profundidade e mãos). A engine define os tipos (`xr::Hand`, `xr::Plane`, `xr::SceneMesh`, `xr::Anchor`), os eventos Lua e os modelos de mão prontos (uma malha com skin feita para o projeto guiada pelas juntas, ou esferas e caixas por junta, com o raio da pinça para apontar), e o que nenhuma plataforma protege (âncoras locais da sessão, limites da área de jogo e o modo de mistura opaco, aditivo ou com alfa) fica no núcleo. Testes: CPU e Lua com uma extensão de teste no runtime de teste.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-213

- **Title:** Conforto e interface em XR como ajudantes de haylen.xr
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: XR e espacial.

Conforto e interface em XR como ajudantes de `haylen.xr`: giro em passos e suave, teletransporte com arco validado pela navegação ou pela física, vinheta durante o movimento, recentrar sentado e em pé, calibração de altura, limites da área de jogo em metros com eventos, painéis de UI no mundo (GUIs no mundo), legendas presas ao mundo ou à cabeça, o botão de entrar em XR de `haylen.ui` (pede a sessão dentro do gesto da pessoa e mostra sem suporte, entrar e sair) e a opção de movimento reduzido da acessibilidade. Testes: CPU com o runtime de teste, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-214

- **Title:** Runtime de XR de desenvolvimento
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: XR e espacial.

Runtime de XR de desenvolvimento: um headset simulado no desktop (teclado e mouse movem a cabeça e os controles, prévia estéreo na janela), para escrever e testar apps de XR sem hardware, ligado só no desenvolvimento. Testes: CPU, projeto de testes na categoria de XR rodando nele.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-215

- **Title:** Janelas e painéis do sistema
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: XR e espacial.

Janelas e painéis do sistema: no visionOS o app em janela continua a janela de hoje e os ornamentos são vistas nativas que um plugin pode pôr pela ponte, e no Android XR o app abre como painel 2D por padrão e passa ao imersivo pela sessão, os dois documentados em `docs/xr/`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-216

- **Title:** Empacotamento de XR nos backends
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: XR e espacial.

Empacotamento de XR nos backends: o Apple configura a cena imersiva no projeto gerado do visionOS e liga os Compositor Services só na fatia do visionOS, o Android declara o OpenXR como recurso opcional no manifesto e traz o loader pelo Gradle, a web serve a página com a política de permissões de XR e lembra que o `haylen app serve` para outro aparelho precisa de contexto seguro, e o desktop instala o loader do OpenXR com o app. Testes: pytest dos backends com as ferramentas gravadas, `haylen project inspect`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-217

- **Title:** Protocolo de checagem de XR em docs/tools/hardware-testing.md
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: XR e espacial.

Protocolo de checagem de XR em `docs/tools/hardware-testing.md`: o que roda no runtime de teste da CI, no simulador do visionOS, no emulador de Android XR (se o dono aprovar) e em hardware (10 minutos com o ritmo de quadros e prazos perdidos do compositor, estados da sessão, poses previstas, permissões e perda de rastreamento), com o resultado não executado registrado quando falta hardware, nunca como aprovado.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-218

- **Title:** Pontos de extensão do 3D, pela regra dos plugins sem limite do grupo BI
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Extensibilidade de 2D e 3D por plugins.

Pontos de extensão do 3D, pela regra dos plugins sem limite do grupo BI: um plugin pode mudar ou acrescentar qualquer capacidade da engine, e todo subsistema 3D que o plano acrescenta oferece o seu ponto de extensão aos plugins nativos e aos plugins em Lua pela mesma interface que as suas partes embutidas usam, documentado com exemplo e testado. Os pontos são pelo menos estes: carregadores de modelo em tempo de execução registrados por extensão de arquivo no registro de tipos de asset (um plugin de suporte a FBX registra o carregador de `.fbx`, e os apps que rodam pacotes de outros apps e o editor web carregam esse formato direto nas plataformas onde o plugin roda, no editor web pela parte Lua ou web do carregador, ou pela parte C++ quando o item dos módulos WebAssembly de plugins no runtime pré-compilado do grupo BI a trouxer, enquanto o `model` embutido é o carregador de `.glb` e `.gltf` registrado do mesmo jeito), conversores de importação que um plugin dá à ferramenta de importação pela contribuição tipada `importConverter` do `plugin.json` (os formatos, o comando que converte para GLB pelo mesmo contrato de entrada e de saída do conversor pelo Blender, e se fica ao lado do Blender ou no lugar dele para cada formato, `unique` por formato, de modo que dois plugins que convertem o mesmo formato falham com os dois nomeados), tipos de asset, passes e recursos do renderizador, nós de material e de shader, efeitos de pós, extensões de física, de navegação e de áudio, tipos de nó e de componente, e módulos Lua. Na web, os plugins rodam pela sua parte `web/` como hoje, e um plugin baixado pode levar as partes de todas as plataformas, cada plataforma rodando a sua. Os itens abaixo detalham cada ponto, e o conteúdo de plugins (a pasta `content/` com o prefixo `@<id>/`, que leva modelos de plugins pela mesma importação) e a auditoria da engine inteira ficam no grupo BI. Testes: o plugin de demonstração do projeto de testes usa cada ponto em todas as plataformas, um carregador de modelo de plugin e um conversor de importação de plugin com fixture própria, pytest da contribuição `importConverter`, e um teste de repositório que confere que cada subsistema registra as suas partes embutidas pelo mesmo registro que os plugins usam.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-219

- **Title:** Plugins de engine dentro de plugins nativos
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Extensibilidade de 2D e 3D por plugins.

Plugins de engine dentro de plugins nativos: um tipo de contribuição `enginePlugin` no `plugin.json`, com fontes C++ (ou bibliotecas estáticas por fatia) compiladas contra os headers públicos de `haylen::engine`, que registra classes `plugins::Plugin` pelo mesmo `Engine::addPlugin` dos apps C++ e os seus módulos `lua::Module` por `lua::ScriptPlugin::addModule` da camada Lua, chamadas pelo player antes de o app começar, em todas as plataformas (ligação estática na web e nos ports, a biblioteca do app no Android compilada sempre que um plugin traz essa parte, e o projeto Xcode compilando as fontes no Apple), com a versão da interface conferida (`engineInterface` no `plugin.json`, recusa clara se não bate). Testes: pytest de cada backend, o plugin de demonstração do projeto de testes com uma parte de engine em todas as plataformas, `docs/platform/plugins.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-220

- **Title:** Extensões em C++ por subsistema, cada uma com exemplo e teste
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Extensibilidade de 2D e 3D por plugins.

Extensões em C++ por subsistema, cada uma com exemplo e teste. Render: passes em pontos fixos do pipeline 3D (antes e depois dos opacos, depois do céu, antes e depois dos transparentes, antes e depois do pós e na sobreposição) e do 2D, que declaram o que leem (profundidade, normal, velocidade e cor da cena) e acessam os recursos do grafo, o material de substituição de um pass, que desenha a cena inteira com um material (profundidade, normais e IDs), e um pipeline de render inteiro próprio, registrado pela mesma interface `graphics3d::Pipeline` que o forward e o forward com clusters embutidos implementam, escolhido por câmera (`camera.pipeline = 'toon-kit.toon'`) e servido com as listas da cena já cortadas e filtradas por etiquetas, os alvos e os estados, também descrito por tabelas em Lua. Câmeras: controles próprios pela interface `graphics3d::CameraControl` dos controles prontos. Luz: tipos de luz próprios pelo contrato de luz dos clusters e do gancho `haylen_light`, técnicas de sombra por passes, e provedores de iluminação global e de reflexos pela interface que as sondas, os lightmaps e a GI dinâmica embutidos implementam, para que um sistema de iluminação de um plugin substitua os embutidos. Nós: tipos de componente de nós 2D e 3D. Materiais e pós: nós de grafo de material e de shader e efeitos de pós. Assets: tipos de asset pelo `assets::Manager::registerType`, que já existe, com os carregadores de modelo por extensão de arquivo, e tratadores de extensões do glTF que leem a extensão de nós, malhas e materiais e criam componentes. Imagens: decodificadores por assinatura e extensão no registro que o PNG, o JPEG, o WebP, o HDR e o EXR embutidos usam, para os formatos que chegam por plugins (DDS, PVR, KTX1, TIFF, JPEG XL e Ultra HDR). Exportadores: escritores por formato no registro que o escritor de GLB usa, para que um plugin escreva USDZ, OBJ, STL ou PLY em tempo de execução, como o USDZ de um produto configurado que a pré-visualização de AR do iOS abre. Física: ganchos de passo, ouvintes de contato, formas próprias e o motor inteiro, pois o `physics3d::World` fala com a Jolt por uma interface de backend que um plugin implementa para usar outro motor com a mesma API C++ e Lua, respondendo `unsupported` com o motivo ao que o seu motor não tem. Navegação: analisadores de geometria de origem e custos de área. Animação: modificadores de esqueleto e nós de grafos de animação. Áudio: efeitos próprios nas cadeias de efeitos por um registro de `audio::Effect` e espacializadores próprios pela interface que o pan e o HRTF embutidos implementam. Partículas: módulos de simulação. XR: runtimes e extensões. Comportamento: tipos de nó dos grafos do `KHR_interactivity`. Terreno, água, céu e vegetação: os próprios de um plugin como componentes e materiais, com a consulta de altura e os analisadores de geometria que a física e a navegação leem. Depuração: desenhadores, painéis do inspetor e comandos do console. Pronto com o guia `docs/core/extending.md` e o plugin de demonstração usando cada um.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-221

- **Title:** Plugins em Lua que melhoram a engine (plugins com implementations igual a lua e source/)
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Extensibilidade de 2D e 3D por plugins.

Plugins em Lua que melhoram a engine (plugins com `implementations` igual a `lua` e `source/`): comportamentos e tipos de componente de nós 2D e 3D, tipos de asset em Lua (`assets.registerType{name, extensions, load = function(bytes, path) ... end}` rodando como corrotina de `haylen.jobs` com orçamento, já que Lua nunca roda em workers), passes de render e efeitos de pós descritos por tabelas (material, ponto do pipeline, entradas e o filtro por etiquetas, como "desenhar os objetos com a etiqueta `outline` com este material"), tratadores de extensões do glTF depois da leitura, nós de script em grafos de animação (avaliados uma vez por quadro por animador, com o custo documentado), comandos do console e desenhadores de depuração. Testes: Lua de cada ponto, projeto de testes na categoria de plugins.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-222

- **Title:** Dados para editores
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Extensibilidade de 2D e 3D por plugins.

Dados para editores: todo tipo de componente, parâmetro de material, propriedade de comportamento e opção de perfil de importação e de preparação declara metadados (tipo, faixa, padrão, nomes de opções, unidade, cor, oculto, só leitura, grupo e dica) em C++ e em Lua, e o inspetor, o contrato do editor web e a serialização das cenas leem os mesmos metadados. Testes: CPU e Lua de que serialização e inspetor concordam.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-223

- **Title:** Os mesmos mecanismos no 2D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Extensibilidade de 2D e 3D por plugins.

Os mesmos mecanismos no 2D: `nodes2d` troca o `NodeContent` fechado pelo registro de tipos de componente e ganha comportamentos em Lua, o renderizador 2D ganha passes de plugins nos seus pontos, e tipos de asset em Lua e o conteúdo de plugins do grupo BI servem os dois. Pronto com as capturas 2D sem mudança e testes de cada ponto.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-224

- **Title:** Modelo de plugin com extensões
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Extensibilidade de 2D e 3D por plugins.

Modelo de plugin com extensões: `templates/plugin` ganha um exemplo de comportamento em Lua, um passe de pós por tabela e uma parte `enginePlugin` em C++ que funcionam em todas as plataformas no primeiro build, e `haylen plugin new` gera os três. A parte `enginePlugin` liga só o núcleo e instala o seu módulo Lua por um `lua::Module` da camada Lua, que o app adiciona com `ScriptPlugin::addModule` só quando roda Lua. Testes: pytest do modelo gerado e compilado.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-225

- **Title:** Campo de distância 2D da cena
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Recursos 2D das referências que a Haylen ainda não tem.

Campo de distância 2D da cena: os oclusores e formas viram um campo de distância que os shaders 2D leem (sombras suaves, brilho e contornos) e que as partículas 2D usam para colidir. Testes: GPU em todas as APIs, Lua, projeto de testes.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-226

- **Title:** Partículas 2D na GPU no nível moderno, com a simulação de hoje na CPU como caminho do portátil e o estado…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Recursos 2D das referências que a Haylen ainda não tem.

Partículas 2D na GPU no nível moderno, com a simulação de hoje na CPU como caminho do portátil e o estado degradado informado. Testes: GPU, benchmark de partículas.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-227

- **Title:** Malhas justas a partir do alfa dos sprites
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Recursos 2D das referências que a Haylen ainda não tem.

Malhas justas a partir do alfa dos sprites: o construtor de atlas traça o contorno do alfa num polígono justo para cortar overdraw dos sprites grandes. Testes: CPU, GPU, benchmark de overdraw.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-228

- **Title:** Camadas com máscaras de ossos nas animações de esqueleto 2D, no mesmo modelo do animador 3D. Testes
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Recursos 2D das referências que a Haylen ainda não tem.

Camadas com máscaras de ossos nas animações de esqueleto 2D, no mesmo modelo do animador 3D. Testes: CPU, Lua.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-229

- **Title:** Modelos 3D dentro de jogos 2D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Recursos 2D das referências que a Haylen ainda não tem.

Modelos 3D dentro de jogos 2D: malhas 3D desenhadas num canvas 2D ordenadas com os sprites (2,5D), e sprites 2D como billboards em 3D, pela composição do grafo de render. Testes: GPU, projeto de testes na categoria de 2D e 3D juntos.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-230

- **Title:** Jolt Physics como dependência em engine/cmake/haylen-dependencies.cmake
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Finished:** 2026-11-26
- **Progress:** No `main` em `ca351b492`, com o requisito x86-64-v2 em `bdfb3647b`, que faz todo build x64 compilar com SSE4.2 e POPCNT e conferir o processador nos pontos de entrada. A Jolt Physics v5.7.0 entra fixada por SHA-256, sem o sistema de jobs, o perfilador e os recursos de GPU dela, e só os arquivos do backend incluem os cabeçalhos da Jolt, como um teste do repositório garante. O tamanho em cada SDK está em `docs/tools/distribution.md`. As verificações passaram no Linux: o GCC e o clang com avisos como erros, 3091 de 3091 testes cada, e os 22 testes da física 3D sob o sanitizer de threads do GCC, com a pilha paralela, depois o formato e o pytest. Falta a execução completa da CI.

Decisão do dono: todo build x64 da engine passa a exigir x86-64-v2, com SSE4.2 e POPCNT, como as engines grandes. Os pontos de entrada do Windows e do Linux conferem o processador na primeira linha e param com uma frase clara. Esse requisito entra num commit próprio, antes da Jolt.

Só os arquivos do backend da Jolt incluem os cabeçalhos dela, e um teste do repositório garante isso. O tipo `haylen.PhysicsWorld` do 2D passa a se chamar `haylen.PhysicsWorld2D`.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Ferramentas, dependências, SDK e CI.

Jolt Physics como dependência em `engine/cmake/haylen-dependencies.cmake`: CPM fixado com SHA-256 na última release, sem o sistema de jobs e o perfilador próprios (o mundo usa o adaptador sobre o `core::JobSystem`), sem o fluxo de objetos de serialização, com a renderização de depuração só nos builds de debug, as flags de SIMD de cada plataforma e arquitetura (incluindo o SIMD do WebAssembly se o build web permitir, sem threads na web), a precisão e o determinismo das convenções do 3D, avisos desligados pelo `haylen_disable_warnings`, patches só se um problema real aparecer (em `engine/cmake/patches/` com `haylen_patched_package_key` e o motivo em `docs/tools/build.md`), compilando no toolchain de cada plataforma e de um port, entrando na junção das bibliotecas estáticas do SDK, com o tamanho medido por plataforma no `docs/tools/distribution.md`. Pronto com o build e os testes passando em todas as fatias que a CI constrói.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [x] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-231

- **Title:** As outras dependências do 3D, cada uma fixada com SHA-256 na última release, com avisos desligados, sem cópia…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Ferramentas, dependências, SDK e CI.

As outras dependências do 3D, cada uma fixada com SHA-256 na última release (ou no último commit do ramo padrão quando não há release), com avisos desligados, sem cópia em paralelo e ligada só onde é usada (no runtime ou só nas ferramentas de host): meshoptimizer (runtime e ferramenta), o transcodificador Basis Universal (runtime) e o codificador (ferramenta), o decodificador Draco (runtime) e o codificador (só nos apps que exportam com Draco), Recast e Detour (runtime), o loader do OpenXR (runtime, só nas plataformas com OpenXR), MikkTSpace (runtime e ferramenta), xatlas (ferramenta e, se o assador em tempo de execução precisar, runtime), a biblioteca de CSG (runtime), a biblioteca de EXR (runtime, com a escrita para exportar imagens HDR), o decodificador da libwebp (runtime, para as imagens WebP e o `EXT_texture_webp`) e o codificador ASTC (só ferramenta), mais os modelos de exemplo e o validador oficiais do glTF, que só a CI baixa para o item de conformidade. Cada escolha fica em `docs/tools/build.md` com o motivo, e o `zstd` e o nlohmann/json que a engine já tem são reusados. O Blender não é dependência: é a ferramenta opcional da máquina de build que a importação acha.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-232

- **Title:** Interação com o Varn
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Ferramentas, dependências, SDK e CI.

Interação com o Varn: a Jolt, a Recast e os jobs de preparação do 3D rodam no `core::JobSystem`, que roda no agendador do Varn que o núcleo possui (o `varn::runtime::Scheduler` sem Lua), e o 3D não pede mais nada ao Varn. Se o `core::JobSystem` precisar de uma barreira ou de um paralelismo novo para o adaptador de jobs da Jolt, ele ganha isso na Haylen. Os dados em lote usam o data view do Varn, e as consultas e cargas assíncronas têm callbacks C++ no núcleo, que a camada Lua entrega como promises de `lua::Promise`. Pronto com `--sanitizers thread` e `address` passando nos testes de física e de preparação.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-233

- **Title:** Ferramenta de host haylen-model em engine/tools/model/, no SDK de desktop ao lado do haylen-content e listada…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Ferramentas, dependências, SDK e CI.

Ferramenta de host `haylen-model` em `engine/tools/model/`, no SDK de desktop ao lado do `haylen-content` e listada em `hostTools` do manifesto do SDK, a única ferramenta que prepara modelos, sobre a biblioteca de formatos da engine (o leitor e o escritor de glTF e o KTX2): recebe os GLB que o Blender converteu e os glTF do app e faz a otimização (meshopt, quantização, texturas em KTX2, LODs e UV2), a preparação de modelos dos perfis de `models`, a codificação de texturas dos perfis de `textures` e os assados (lightmaps, sondas, navmesh, oclusores, impostores, LODs, colisão por decomposição convexa, fratura e texturas de animação de vértices) por subcomandos, que o build do app e os comandos `haylen app import`, `haylen app export` e `haylen app bake <tipo>` chamam, com saída determinística e cache por hash. O `haylen doctor` lista o Blender como ferramenta opcional da importação 3D, com a versão e o caminho onde o achou, ou com a frase que diz como instalá-lo. Testes: pytest dos comandos com a ferramenta e o Blender gravados, pytest do `doctor` com e sem o Blender, CPU da ferramenta, `docs/tools/commands.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-234

- **Title:** O build dos apps com 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Ferramentas, dependências, SDK e CI.

O build dos apps com 3D: `haylen app shaders` compila os shaders 3D, as variantes usadas e os `.materialgraph`, o build codifica as texturas pelos perfis de `textures`, importa os outros formatos de modelo e prepara os glTF pelos perfis de `models`, a preparação inclui modelos, KTX2 e navmeshes no pacote, a release protegida guarda tudo em pedaços lidos por faixa, a verificação de Release continua recusando qualquer arquivo em claro, e o servidor de desenvolvimento recompila shaders e grafos ao salvar. Testes: pytest de cada passo, job `release` da CI com um app 3D.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-235

- **Title:** Esquemas
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Ferramentas, dependências, SDK e CI.

Esquemas: `tools/haylen/schemas/haylen.schema.json` com as seções `rendering`, `textures`, `models`, `physics3d`, `xr` e `modules`, e `plugin.schema.json` com `enginePlugin`, `engineInterface` e o conteúdo de plugins do grupo BI, cada valor validado uma vez na resolução com frases que dizem o que está errado e o que fazer. Testes: pytest de valores válidos e inválidos.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-236

- **Title:** Backends com 3D e XR
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Ferramentas, dependências, SDK e CI.

Backends com 3D e XR: o Apple liga as bibliotecas Metal pré-compiladas do 3D e, no visionOS, a cena imersiva e os Compositor Services, o Android leva os formatos de textura do aparelho, o OpenXR opcional e a biblioteca do app quando um plugin tem parte de engine, a web leva o transcodificador do Basis no runtime, o WebXR e a política de permissões, e o desktop instala o loader do OpenXR e as bibliotecas novas com o app e nos instaladores. Testes: pytest de cada backend com as ferramentas gravadas, `docs/tools/distribution.md` com a tabela de suporte do 3D e do XR por plataforma e as versões mínimas que cada recurso exige.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-237

- **Title:** O manifesto do SDK registra por fatia os runtimes de XR que ela traz e o esquema sdk.schema.json os descreve…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Ferramentas, dependências, SDK e CI.

O manifesto do SDK registra por fatia os runtimes de XR que ela traz e o esquema `sdk.schema.json` os descreve, e um build de app que pede XR numa fatia sem o runtime para com a frase que diz qual SDK construir. Testes: pytest.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-238

- **Title:** CI sem jobs novos e sem repetir provas, pelas regras do AGENTS.md
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Ferramentas, dependências, SDK e CI.

CI sem jobs novos e sem repetir provas, pelas regras do `AGENTS.md`: o conjunto pequeno de todo push (o job `format` e os testes da engine do job `tests` no Linux e no macOS) ganha só os testes CPU, NullDevice e Lua do 3D, que rodam no mesmo `haylen-tests` e no mesmo tempo de 10 a 15 minutos, e os pytest do tooling 3D com o Blender e as ferramentas gravados. Tudo o mais roda só na matriz completa iniciada à mão, dentro dos jobs que já existem: as referências de GPU 3D nos passos de GPU do job `tests` (lavapipe e llvmpipe no Linux, WARP no Windows e Metal no macOS), no `android-gpu` (o emulador com Vulkan e OpenGL ES) e no `web` (o Chrome sem janela com WebGPU e WebGL2), os modelos de exemplo oficiais do glTF nesses mesmos passos de GPU, a conversão real pelo Blender e o validador oficial do glTF num passo da matriz completa do job `tests` no Linux, as categorias 3D nos shards do `test-project` no player headless, os fuzzers novos no `fuzz`, a física, a navegação e a preparação 3D no `sanitizers`, e um app 3D nos jobs de apps e de Release. Os caches de dependências e de ferramentas incluem os novos nas suas chaves, sob os prefixos do bucket `haylen-ci`, e o tempo do conjunto pequeno e da matriz completa medido antes e depois fica dentro do que o `AGENTS.md` pede. Pronto com a CI verde e `docs/tools/testing.md` atualizado.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-239

- **Title:** Testes de regras do repositório
- **Status:** todo
- **Type:** test
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Ferramentas, dependências, SDK e CI.

Testes de regras do repositório: `test_layer_isolation.py` (2D e 3D separados, bindings sem host), `test_file_names.py` (assets 3D em dash-case), `test_cmake_names.py` (alvos novos com traços) e `test_docs.py` cobrem as pastas e páginas novas. Testes: `uv run pytest`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-240

- **Title:** Testes em GPUs e aparelhos reais pelo docs/tools/hardware-testing.md
- **Status:** todo
- **Type:** test
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Ferramentas, dependências, SDK e CI.

Testes em GPUs e aparelhos reais pelo `docs/tools/hardware-testing.md`: as categorias 3D e os benchmarks em GPUs reais alugadas da AWS e da Azure para Direct3D 12, Direct3D 11, Vulkan e OpenGL no Windows e no Linux (num lote só, com timer de desligamento e tudo apagado depois), nos aparelhos do dono (iPhone 13, Apple TV 4K de primeira geração e o notebook Windows com NVIDIA) e o que só um aparelho mostra (desempenho real, temperatura e telas HDR). Pronto com os resultados registrados por aparelho.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-241

- **Title:** Categorias novas do projeto de testes em samples/tests/source/categories/, cada uma com manifest.lua, um…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Amostras.

Categorias novas do projeto de testes em `samples/tests/source/categories/`, cada uma com `manifest.lua`, um arquivo por teste, código de prefixo e três dígitos, cartão com o Lua real que faz o que se vê, botão de voltar na área segura, entrada por mouse, toque, teclado, gamepad e controle de TV, e rodando limpa no player headless ou com o motivo de `headless`: `graphics-3d` (G3D: câmeras, controles, malhas, instâncias, culling, LOD, transparência, várias visões, antisserrilhado, escala de resolução e pós), `materials-3d` (M3D: o PBR e cada extensão, os outros modelos de luz, shaders próprios, grafos, materiais prontos e decalques), `lighting-3d` (L3D: luzes, sombras, IBL, sondas, GI, neblina, céu e HDR), `models-3d` (MDL: GLB e `.gltf`, extensões, KTX2, WebP, importação e preparação de modelos, streaming e exportação), `animation-3d` (A3D), `nodes-3d` (N3D: árvore, componentes, comportamentos, cenas, prefabs, picking e gizmos), `physics-3d` (P3D, com cada problema comum e a solução lado a lado), `navigation-3d` (NAV: navegação 3D, consultas espaciais e sentidos da IA), `audio-3d` (S3D), `effects-3d` (E3D: partículas, rastros, procedural, splats, nuvens de pontos e volumes), `terrain-3d` (TER: terreno, água e vegetação), `xr` (XRS, no runtime de desenvolvimento e nos runtimes reais) e `hybrid` (HYB: 2D e 3D juntos), cada prefixo diferente de todos os das categorias 2D (as categorias de um contexto que também existe no 2D levam `3D` no código, como os módulos levam `3d` no nome, e não levam a navegação em NAV, que junta a navegação, as consultas espaciais e os sentidos da IA, nem as de contextos sem 2D: o glTF em MDL, o terreno em TER, o XR em XRS e o híbrido em HYB), mais testes novos em `plugins` (PLG) para cada ponto de extensão. Cada capacidade 3D do plano tem pelo menos um teste com código nessas categorias, para que o dono teste tudo o que a engine tem pela lista do menu, e um item do plano só fecha com o seu teste na lista. A lista dos códigos fica em `samples/tests/README.md`. Pronto com o `haylen-headless samples/tests` terminando com "Ran N tests, and none failed" e as categorias conferidas no player desktop, nos simuladores de iOS, tvOS e visionOS, no Mac Catalyst, no emulador Android (Vulkan e OpenGL ES) e no navegador (WebGPU e WebGL2).

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-242

- **Title:** Um jogo 3D completo em samples/games/ com nome e arte próprios no estilo da família da Tiny Island levado ao…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Amostras.

Um jogo 3D completo em `samples/games/` com nome e arte próprios no estilo da família da Tiny Island levado ao 3D (guia de estilo no README com paleta, contorno, luz e tamanhos de cada tipo de asset): exploração em terceira pessoa numa ilha com terreno, água com barco e flutuação, ciclo de dia e noite, personagens animados com IK de pés, inimigos com navegação, física de objetos, partículas, áudio 3D e UI, com todos os dispositivos de entrada e o desempenho medido nos celulares do dono. Pronto quando roda em todas as plataformas com as capturas olhadas.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] Pronto quando roda em todas as plataformas com as capturas olhadas.
- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-243

- **Title:** Um jogo 3D de mundo aberto numa cidade em samples/games/, com nome e arte próprios no estilo da família da…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Amostras.

Um jogo 3D de mundo aberto numa cidade em `samples/games/`, com nome e arte próprios no estilo da família da Tiny Island levado ao 3D, sem nome, personagens, arte ou aparência de jogo existente, que usa todos os recursos possíveis da engine em todas as plataformas: uma cidade dividida em bairros que a engine carrega e descarrega conforme o jogador anda, pelo streaming de mundo e pelo conteúdo sob demanda em pacotes (cada bairro um grupo de conteúdo `onDemand` que chega por faixas, com a cidade sempre jogável enquanto o próximo bairro carrega e níveis de detalhe e impostores ao longe); personagem em terceira pessoa que anda, corre, pula, nada e entra e sai de carros, carros com física de veículo, câmera de perseguição e trânsito; pedestres, trânsito e inimigos com IA (árvores de comportamento, sentidos de visão e audição, perseguição e fuga) andando pela navegação 3D com multidão e desvio; tiros com raycast e projéteis, rastros e traçantes, clarão do cano, faíscas, fumaça, explosões e destroços com física, decalques de impacto e destruição; som 3D posicional com Doppler dos motores, tiros, sirenes e ambiente de cada bairro, e música que muda com a ação; ciclo de dia e noite, clima com chuva e neblina e luzes da cidade à noite; interface com HUD, minimapa, mapa da cidade, menus, missões simples, salvar e carregar; controle por teclado e mouse, gamepad, toque com joystick virtual e controle de TV, com a acessibilidade da engine. O README do jogo traz o guia de estilo e as metas de desempenho medidas nos aparelhos modestos do dono, e testes de UI conferem que o jogo abre, carrega um bairro novo e volta ao menu em cada plataforma. Roda no desktop, no iOS e iPadOS, no tvOS, no Mac Catalyst, no visionOS no modo plano, no Android e na web, com o comportamento do nível portátil definido em cada recurso. O que o jogo pede de cada subsistema, cada coisa pelo seu item e nada feito no jogo que a engine deveria dar: conteúdo e mundo (o streaming de mundo com os grupos `onDemand`, o streaming de conteúdo 3D, os níveis de detalhe com HLOD e impostores, o deslocamento da origem dos mundos grandes e os modelos glTF preparados pelos perfis de `models` e de `textures`); render (o núcleo do renderizador com instâncias e lotes, o culling com oclusão, as luzes em clusters da cidade à noite, as cascatas do sol, o céu com o ciclo de dia e noite, a neblina, o pós, o antisserrilhado e a escala de resolução no celular, e as várias visões para o minimapa); materiais e efeitos (o PBR, os decalques de impacto, os materiais prontos de superfícies molhadas, as partículas 3D na CPU e na GPU para chuva, faíscas, fumaça e explosões, os rastros e traçantes e a fratura dos destroços); nós e animação (a árvore de nós com componentes e comportamentos em Lua, o animador com camadas e máscaras, as árvores de mistura, o movimento da raiz, os pés no chão do IK e o ragdoll); física (o personagem com degraus e rampas, os veículos com rodas e a câmera de perseguição em braço de mola, os corpos com CCD para projéteis, as consultas em lote para os tiros e os sensores); navegação e IA (a malha de navegação com obstáculos dinâmicos, a multidão de pedestres, os grafos de caminhos do trânsito, as árvores de comportamento de `haylen.ai` e os sentidos da IA); áudio (a posição 3D com Doppler, a oclusão e as zonas de reverberação de cada bairro e a música de `haylen.audio`); entrada e UI (o mapa de ações com teclado e mouse, gamepad, toque com joystick virtual e controle de TV, o mouse relativo, a HUD e os menus de `haylen.ui` com rótulos presos ao mundo e a acessibilidade do 3D); e plataforma (o armazenamento para salvar e carregar, o estado térmico e os orçamentos de luz e sombra do perfil de celular). Um teste de cada um desses usos já existe no projeto de testes pela categoria do seu item, então o jogo só junta o que a lista do menu já prova.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-244

- **Title:** Um app 3D de produto real com dados falsos em samples/apps/
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Amostras.

Um app 3D de produto real com dados falsos em `samples/apps/`: um configurador de produto (por exemplo móveis ou tênis) com órbita, troca de variantes de material, ambiente HDR, anotações em GUIs no mundo, exportação de GLB e, com um plugin de AR, a visualização no ambiente, seguindo a navegação de `haylen.ui` das amostras de app. Pronto em todas as plataformas.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-245

- **Title:** Amostras de estresse 3D em samples/stress/, cada uma com leitura na tela do tempo de quadro e das contagens
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Amostras.

Amostras de estresse 3D em `samples/stress/`, cada uma com leitura na tela do tempo de quadro e das contagens: muitas malhas (100 mil instâncias com LOD e culling), muitas luzes (mil luzes com clusters), multidão (mil personagens com skin instanciado e navegação), muitos corpos 3D (Jolt), mundo grande em streaming e partículas 3D (CPU e GPU).

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-246

- **Title:** Uma amostra de XR em samples/xr/ (categoria nova)
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Amostras.

Uma amostra de XR em `samples/xr/` (categoria nova): galeria espacial com controles e mãos (pelo plugin), painéis de GUI no mundo, teletransporte e giro em passos, passthrough pelo plugin onde existe, e o modo plano com mouse e toque quando não há XR, rodando no runtime de desenvolvimento, no simulador do visionOS e nos runtimes reais.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-247

- **Title:** Uma amostra C++ 3D em samples/cpp/ que usa a API C++ do 3D e registra um plugin de engine com um passe de…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Amostras.

Uma amostra C++ 3D em `samples/cpp/` que usa a API C++ do 3D e registra um plugin de engine com um passe de render próprio, provando o caminho C++ e a extensão em C++.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-248

- **Title:** Arte 3D das amostras feita para o projeto, com as ferramentas de geração de modelos em tools/ que escrevem…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Amostras.

Arte 3D das amostras feita para o projeto, com as ferramentas de geração de modelos em `tools/` que escrevem GLB (testadas por pytest), as texturas pintadas pelo `codex` com `$imagegen`, as bordas e os mapas conferidos pelos checadores de imagens, e nenhuma arte de terceiros.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-249

- **Title:** Todo recurso 3D funciona em todas as plataformas e APIs gráficas da Haylen, ou a doc diz onde não e por quê…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Testes e benchmarks.

Todo recurso 3D funciona em todas as plataformas e APIs gráficas da Haylen, ou a doc diz onde não e por quê, com testes de GPU em cada API e amostras. Este item se cumpre quando cada item das fases acima estiver feito com as checagens de plataforma que pede e a tabela de suporte de `docs/tools/distribution.md` e de `docs/graphics/rhi.md` estiver completa.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-250

- **Title:** Organização dos testes do 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Testes e benchmarks.

Organização dos testes do 3D: `engine/tests/3d/<contexto>/` para cada módulo, `engine/tests/math/` para os tipos 3D, `engine/tests/xr/` com o runtime de teste, `engine/lua/tests/3d/<contexto>/` para os testes que rodam Lua de cada módulo e `engine/lua/tests/math/` para os tipos 3D em Lua, suítes com sufixo `Test` nomeadas pelo assunto, dados em `engine/tests/data/gltf/`, `engine/tests/data/3d/` e `engine/tests/data/gpu/3d/`, e as fixtures de teste do 3D (cubo, cilindro, icosfera, hierarquia, personagem animado com skin e morph, grade de materiais em 7x7 e as texturas de grade de cor, metálico-rugosidade e normal) com nomes em dash-case. Pronto com `docs/tools/testing.md` descrevendo.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-251

- **Title:** Testes de conformidade de GPU para cada recurso novo da RHI no haylen-gpu-tests, em todas as APIs
- **Status:** todo
- **Type:** test
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Testes e benchmarks.

Testes de conformidade de GPU para cada recurso novo da RHI no `haylen-gpu-tests`, em todas as APIs: programa com uniforms e texturas, profundidade e stencil com MSAA, alvos em cubo, array e mips, índices de 16 e 32 bits com mil instâncias, texturas comprimidas nativas ou alternativa explícita, compute e storage (e recusa no WebGL2 e no OpenGL ES 3.0), barreiras sem erros de validação, mil pipelines sem compilar no quadro, perda de dispositivo, leitura assíncrona RGBA e HDR, mistura de 3D com HUD 2D, atlas de sombras de profundidade e de cubo, imagens externas de XR, tempos de GPU, cem ciclos de criar e destruir, reflexão igual ao pacote, MSAA de 2x, 4x e 8x pela capacidade, draws indiretos e escala negativa. O teste de calor de 10 minutos fica nos aparelhos reais. Pronto com cada caso verde ou com `unsupported` conferido.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-252

- **Title:** Imagens de referência do 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Testes e benchmarks.

Imagens de referência do 3D: casos do renderizador com a tolerância de `test::ImageComparison` de cada caso, saídas inteiras (IDs, stencil e profundidade) comparadas exatas, alvos HDR comparados em float com NaN sempre como falha, sequências de quadros com jitter determinístico para TAA e reflexos, regeneradas só com `HAYLEN_GPU_REFERENCES=write` a partir de uma GPU real e olhadas de perto antes de entrar, nunca imagens geradas. Pronto com as referências cobrindo cada item visual das fases.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-253

- **Title:** Quadro sem alocação no 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Testes e benchmarks.

Quadro sem alocação no 3D: testes com `test::AllocationTracker` de que um quadro que desenha o que o anterior desenhou não aloca no renderizador 3D, nos nós, na animação, na preparação de luzes e sombras, no passo da física depois do aquecimento (a Jolt pelo alocador temporário) e nas partículas.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-254

- **Title:** Testes Lua de cada módulo 3D
- **Status:** todo
- **Type:** test
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Testes e benchmarks.

Testes Lua de cada módulo 3D: paridade com o C++, handles destruídos, frases de erro, opções desconhecidas recusadas, promises e dono, limpeza ao fim da cena, e o teste que cede (`yield`) através de cada binding que chama Lua, como o `AGENTS.md` pede.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-255

- **Title:** Benchmarks do 3D no haylen engine bench, com suítes novas e as métricas P50, P95 e P99 de CPU e GPU, tempo de…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Testes e benchmarks.

Benchmarks do 3D no `haylen engine bench`, com suítes novas e as métricas P50, P95 e P99 de CPU e GPU, tempo de GPU por pass, memória, draw calls e alocações: `render3d` (1 milhão de triângulos estáticos, 100 mil instâncias com culling, 500 materiais PBR, 256 e 1000 luzes e sombras), `nodes3d` (100 mil nós), `animation3d` (500 personagens com 64 juntas e multidão instanciada), `physics3d` (pilhas, ragdolls, veículos e 10 mil corpos), `navigation3d` (mil agentes e tempo de assar), `particles3d` (CPU e GPU), `gltf` (carga fria e quente e streaming), `lua3d` (APIs em lote) e `xr` (estéreo fora da tela no runtime de teste), mais a regressão do 2D, com os resultados por aparelho em `docs/tools/benchmarks.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-256

- **Title:** Checagens de plataforma do 3D em cada plataforma que o item toca
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Testes e benchmarks.

Checagens de plataforma do 3D em cada plataforma que o item toca: compilar e empacotar Debug e Release a partir de um checkout limpo, pacote Lua em zip com GLB, `.gltf` e texturas, todos os dispositivos de entrada, mudança de tamanho, densidade e área segura, pausa e retomada repetidas, recuperação do dispositivo de GPU, carga de glTF sem bloquear, shaders do build presentes, glTF malformado sem derrubar o app, 3D com 2D e UI, áudio 3D nas interrupções, caminhos de gravação sem escapar da pasta e 10 minutos sob calor e pouca memória nos celulares, com capturas só da janela do app ou da página.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-257

- **Title:** Auditoria final do 3D, depois de todas as fases
- **Status:** todo
- **Type:** task
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Testes e benchmarks.

Auditoria final do 3D, depois de todas as fases: os shaders e os pipelines de todos os programas 3D medidos no Adreno 610 e no Apple TV 4K de primeira geração (variantes no lugar de ramos que leem texturas, como o `AGENTS.md` pede), as alocações, a memória e os tempos de CPU e de GPU de cada suíte de benchmark comparados com os orçamentos de cada item, a revisão de que nada do 2D mudou sem pedido (testes 2D, referências de GPU 2D, capturas das categorias 2D antes e depois e o `haylen engine bench` 2D) e a conferência de cada capacidade de `graphics3d.capabilities()` contra o seu teste de GPU em cada API, com cada achado corrigido na raiz e medido antes e depois. Pronto com os números em `docs/tools/benchmarks.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-258

- **Title:** Bloco docs/3d/ com índice e guias, um arquivo por assunto com os nomes que o mapa das seções usa
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Documentação.

Bloco `docs/3d/` com índice e guias, um arquivo por assunto com os nomes que o mapa das seções usa: `coordinates.md` (coordenadas e unidades), `math.md`, `rendering.md` (renderizador, níveis, passes e grafo), `cameras.md` (câmeras e controles), `meshes.md` (malhas e geometria), `materials.md`, `shaders.md` (contrato de superfície e grafos), `lighting.md` (luzes e sombras), `environment.md` (céu, neblina, IBL, sondas e GI), `post-processing.md`, `models.md` (o formato em GLB e em `.gltf`, a importação dos outros formatos pelo Blender, a preparação, a exportação e cada extensão), `animation.md`, `nodes.md` (nós e cenas), `physics.md` (com os problemas comuns), `navigation.md` (com os sentidos da IA), `spatial.md`, `particles.md`, `terrain.md` (terreno, água e vegetação), `procedural.md` e `performance.md`, mais `docs/audio/spatial.md` no bloco de áudio, cada um com exemplos de código e ligado ao índice `docs/README.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-259

- **Title:** Bloco docs/xr/ com índice e guias
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Documentação.

Bloco `docs/xr/` com índice e guias: sessões e ciclo de vida, runtimes por plataforma (OpenXR, Android XR, visionOS, WebXR e AR de celular por plugin), entrada e controles, renderização e conforto, recursos por plugin e o protocolo de checagem em hardware.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-260

- **Title:** Páginas de referência novas em docs/lua-api/
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Documentação.

Páginas de referência novas em `docs/lua-api/`: `graphics3d`, `lighting3d`, `nodes3d`, `animation3d`, `physics3d`, `navigation3d`, `particles3d`, `spatial3d`, `procedural3d`, `terrain3d`, `gltf` e `xr`, com cada função, tipo, método, propriedade, opção, padrão, evento e mensagem de erro, listadas em `docs/lua-api/README.md` e no índice do bloco.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-261

- **Title:** Guias atualizados na mesma mudança de cada item
- **Status:** todo
- **Type:** docs
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Documentação.

Guias atualizados na mesma mudança de cada item: `docs/graphics/rhi.md`, `docs/graphics/shaders.md`, `docs/graphics/rendering.md`, `docs/core/architecture.md`, `docs/core/lifecycle.md`, `docs/platform/plugins.md`, `docs/platform/ports.md`, `docs/audio/` (áudio 3D), `docs/input/` (controles de XR e captura de ponteiro), `docs/ui/` (GUIs no mundo), `docs/content/` (modelos e texturas comprimidas), `docs/tools/build.md`, `docs/tools/distribution.md`, `docs/tools/testing.md`, `docs/tools/commands.md`, `docs/tools/benchmarks.md`, `docs/tools/api-policy.md` (APIs em lote e handles 3D) e o `README.md` com os recursos 3D e de XR.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-262

- **Title:** Guia docs/core/extending.md de como crescer a engine em 2D e em 3D por plugins nativos e por plugins em Lua…
- **Status:** todo
- **Type:** docs
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Documentação.

Guia `docs/core/extending.md` de como crescer a engine em 2D e em 3D por plugins nativos (parte de engine e parte nativa) e por plugins em Lua, com um exemplo completo de cada ponto de extensão.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-263

- **Title:** O AGENTS.md descreve o 3D e o XR no presente
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Documentação.

O `AGENTS.md` descreve o 3D e o XR no presente: a árvore `3d/`, os namespaces e módulos Lua novos, o contexto `xr`, as convenções de coordenadas e unidades, o grafo de render comum, a ordem do quadro, os níveis portátil e moderno, as regras de extensão por plugins (parte de engine e conteúdo de plugins), as dependências novas e os testes, junto com cada mudança que muda uma regra.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-264

- **Title:** Revisar o projeto inteiro de novo em busca de bugs, código legado, código sem uso, erros, condições de…
- **Status:** todo
- **Type:** task
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Revisão.

Revisar o projeto inteiro de novo em busca de bugs, código legado, código sem uso, erros, condições de corrida e falhas que derrubam o app, corrigindo só o que de fato precisa, com teste de regressão para cada correção, e a legibilidade de cada arquivo.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-266

- **Title:** Acordar na hora certa no modo onChange do window.redraw
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Revisão.

Acordar na hora certa no modo `onChange` do `window.redraw`: o cursor que pisca, o carrossel com autoplay e uma mensagem com duração desenham todo quadro enquanto aparecem, porque pedem um quadro a cada quadro. Eles pedem só o quadro do próximo instante em que mudam (a troca do cursor, o próximo slide, o fim da mensagem), por um acordar agendado da engine que o laço de quadros respeita, e um app parado com um campo em edição desenha poucos quadros por segundo. Conferir também o modo `onChange` no modo Worker da web e nos desktops de Windows e Linux. Testes: NullDevice contando quadros com o cursor, o carrossel e a mensagem, e a medida no moto g8 plus.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-267

- **Title:** Revisão de desempenho da engine inteira, medida nos aparelhos modestos, na web e nos desktops: shaders de…
- **Status:** todo
- **Type:** task
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Revisão.

Revisão de desempenho da engine inteira, medida nos aparelhos modestos (o moto g8 plus, o iPad de 6ª geração e o Apple TV 4K de 1ª geração), na web e nos desktops: shaders de todos os programas, renderizador 2D (lotes, chamadas de desenho, envios ao GPU, sobreposição de passes de vidro, desfoque e transições), UI e texto por quadro, áudio, física, chamadas entre C++ e Lua, alocações, partida do app e memória. Cada achado é corrigido na raiz com a medição antes e depois, sem perder qualidade. Existe: o swapchain que toma a rotação da tela (`gpu::SurfaceTurn` e `getPassTurns`), as variantes de composição (`composite`, `composite_lit` e `composite_plain`), de luz (`light`, `light_shadowed`, `light_uniform` e `light_uniform_shadowed`) e de texto (`text_plain`), sprites, malhas e formas que leem a textura pelo nível da própria coordenada, a forma que recebe o tamanho do pixel do vertex stage, a elipse que acha o ponto mais próximo da borda pelo evoluto, a camada iluminada que desenha sem luz os desenhos que recebem as luzes como o fundo e só cria as imagens de emissão, superfície e info quando um desenho precisa delas, e os vidros que compartilham o fim do passe do destino e pulam a refração e a borda que não têm. Falta: persistir o cache de pipelines entre execuções, pelo item de cache de pipelines da fase de RHI, gerar os campos de distância dos glifos fora da thread do quadro, compilar o batch de várias texturas em variantes de dois, quatro e oito braços no lugar da cadeia de oito `if` que o Adreno roda inteira, como a regra do `AGENTS.md` sobre passos que leem texturas pede, mesmo com dois programas a mais em cada pacote de material, baixar o custo do shader do vidro com refração e borda, a revisão de CPU (áudio, física, Lua e alocações) e as medições no iPad, no Apple TV e na web.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-268

- **Title:** O AGENTS.md com tudo o que for relevante do projeto que mudar neste grupo
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Revisão.

O `AGENTS.md` com tudo o que for relevante do projeto que mudar neste grupo.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-269

- **Title:** Revisar este grupo inteiro no fim, item por item, conferindo que cada pedido está feito, testado e documentado
- **Status:** todo
- **Type:** task
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Revisão.

Revisar este grupo inteiro no fim, item por item, conferindo que cada pedido está feito, testado e documentado.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-270

- **Title:** Engine isolada do sistema e C++ separado da camada Lua
- **Status:** todo
- **Type:** epic
- **Priority:** medium
- **Complexity:** 9

#### Description

A Haylen é só a engine: os plugins nativos do repositório irmão de plugins têm toda a comunicação com os sistemas e os seus samples testam tudo aquilo, e o C++ da engine fica separado da camada Lua que o leva aos scripts. O que falta é a prova automática dos samples desses plugins, a revisão final do grupo e a conferência dos itens de BD que mudam com a camada Lua.

Convenções desta lista: "todas as plataformas" quer dizer macOS, Windows, Linux, iOS e iPadOS, Mac Catalyst, tvOS, visionOS, Android (celular, tablet e TV) e web, mais o port de teste. Um item fala do repositório irmão de plugins quando o trabalho é nele, que guarda um commit só, emendado e enviado com força, e cada plugin de lá tem o seu `sample/`, que testa o que o plugin faz de forma automática nos simuladores, no emulador e no Chrome sem janela. "Pronto quando" diz o que precisa estar verdadeiro para marcar o item.

#### Acceptance criteria

- [ ] Todos os cartões deste épico estão em done, com a revisão final do grupo feita item por item.

#### Attachments

- None

### KB-271

- **Title:** Os samples de cada plugin do repositório irmão de plugins testam tudo o que a engine deixa aos plugins, de…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-270 · Engine isolada do sistema e C++ separado da camada Lua](#kb-270)

#### Description

Etapa: Permissões e capacidades fora da engine.

Os samples de cada plugin do repositório irmão de plugins testam tudo o que a engine deixa aos plugins, de forma automática, nos simuladores, no emulador, no navegador e só no aparelho real o que só ele mostra: `permissions`, `local-network`, `media-session`, `notifications` e cada plugin com permissão, cada `sample/` com o seu teste de UI (XCUITest em `ui-tests/` e UIAutomator) pelo `haylen test --ui`, e o `AGENTS.md` daquele repositório dizendo como rodar cada um. Pronto quando cada sample passa nos alvos que o seu `plugin.json` lista e o relatório diz o que só um aparelho mostrou.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] Pronto quando cada sample passa nos alvos que o seu `plugin.
- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-272

- **Title:** Os builds da CI falham com qualquer aviso nos alvos da engine, para que as correções de avisos tenham um…
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-24
- **Parent:** [KB-270 · Engine isolada do sistema e C++ separado da camada Lua](#kb-270)

#### Description

Todo build da CI trata aviso como erro nos alvos da engine, pela opção `HAYLEN_WARNINGS_AS_ERRORS`, e nenhum alvo de dependência imprime aviso. Os avisos de todas as plataformas estão corrigidos na causa.

#### Acceptance criteria

- [x] A execução completa `45469392035` compilou todos os jobs, Windows com MSVC, Linux x86_64 com GCC e Clang, macOS, as fatias Apple, Android e web, sem nenhum aviso.

#### Attachments

- [Build](docs/tools/build.md)
- [Testes](docs/tools/testing.md)

### KB-273

- **Title:** Revisar este grupo inteiro no fim, item por item, conferindo que cada pedido está feito, testado e…
- **Status:** todo
- **Type:** task
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-270 · Engine isolada do sistema e C++ separado da camada Lua](#kb-270)

#### Description

Etapa: Permissões e capacidades fora da engine.

Revisar este grupo inteiro no fim, item por item, conferindo que cada pedido está feito, testado e documentado, nos dois repositórios.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-274

- **Title:** Itens de BD que mudam com a camada Lua, a conferir quando cada um for feito
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-270 · Engine isolada do sistema e C++ separado da camada Lua](#kb-270)

#### Description

Etapa: Itens de BD que mudam com a camada Lua.

Itens de BD que mudam com a camada Lua, a conferir quando cada um for feito: "Organização do código 3D" (os bindings em `engine/lua/src/3d/<contexto>/`, os testes Lua em `engine/lua/tests/3d/<contexto>/`, os namespaces `haylen::lua::<contexto>3d` e as regras de `test_lua_layer.py`), "Plugins internos do 3D" (os plugins não instalam Lua, e cada módulo `haylen.<módulo>3d` é um `lua::modules::<Nome>3DModule` registrado em `lua::modules::BuiltInModules`), "Handles e threads de todo objeto 3D" (os userdata ficam na camada Lua sobre os handles do núcleo), "Dados em lote" (a API em lote é pública em C++ no núcleo e o binding só a expõe), "Desenho de depuração 3D" (`graphics3d.debug` na camada Lua sobre os desenhadores do núcleo), "Comportamentos em Lua presos a nós" (o núcleo tem a interface C++ de comportamento de `nodes3d` chamada em lote por tipo, e os comportamentos Lua a implementam na camada Lua), "Inspetor 3D" (os valores Lua pelo provedor da camada Lua), "Plugins de engine dentro de plugins nativos" e "Modelo de plugin com extensões" (a contribuição `enginePlugin` registra classes `plugins::Plugin` e `lua::Module`), "Interação com o Varn" (os jobs do 3D rodam no `core::JobSystem` sobre o `varn::runtime::Scheduler`), e a decisão "se os módulos 3D entram em todo app" (a chave `modules` decide o plugin de engine e o seu módulo Lua juntos).

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-275

- **Title:** Desfoque progressivo, polígonos com morph, layouts e rolagem aninhada
- **Status:** todo
- **Type:** epic
- **Priority:** medium
- **Complexity:** 9

#### Description

Recursos de UI e de gráficos dos toolkits nativos que fazem sentido para a Haylen, cada um com C++, Lua, testes, documentação e um teste do projeto de testes, em todas as plataformas e APIs gráficas.

#### Acceptance criteria

- [ ] Todos os cartões deste épico estão em done, com a revisão final do grupo feita item por item.

#### Attachments

- None

### KB-276

- **Title:** Desfoque progressivo
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-275 · Desfoque progressivo, polígonos com morph, layouts e rolagem aninhada](#kb-275)

#### Description

Desfoque progressivo: hoje a engine desfoca a imagem inteira (`graphics2d::PostProcess::blur`), o fundo atrás de um vidro com um raio só (`graphics2d::Glass::blur`) e imagens na CPU (`graphics::ImageFilters::blur`), mas nenhum desfoque cujo raio muda ao longo da área. Um desfoque progressivo descreve o raio por um mapa: linear (pontos de início e fim e paradas de fração e raio, com o raio interpolado suavemente entre as paradas), radial (centro, raio e paradas, para um foco no meio) e um mapa vindo de uma textura ou de um material do app, para mapas procedurais. Ele vale para o conteúdo de um canvas, de um sprite ou de um nó da UI (por exemplo uma imagem de cabeçalho que se desfaz no fundo da página) e para o fundo atrás de um vidro, com o tratamento da borda escolhido: limitado à área ou sem limite, quando o desfoque passa da borda e se mistura ao que está atrás. O custo segue a área e nunca percorre o raio, como o vidro: uma pirâmide de imagens de metade do tamanho e menores, em que cada pixel lê o nível do seu raio e mistura os dois níveis vizinhos, e o passo compila numa variante própria do programa, para quem não usa não pagar. As apresentações (sheets, diálogos e popovers) e os popups ganham o desfoque do que fica atrás com a cor e a opacidade do véu, recortado pela forma do cartão, e o tema diz os valores padrão. Em Lua, as opções `blur` dos desenhos e dos nós da UI aceitam um número ou uma tabela com `kind` (`'linear'`, `'radial'` ou `'map'`), os pontos, as paradas e a borda. Testes: CPU da interpolação das paradas e dos mapas, NullDevice dos passos e das variantes, GPU com imagens de referência em todas as APIs, nada alocado num quadro igual ao anterior, captura antes e depois olhada de perto e o custo medido de uma camada que cobre a tela num aparelho modesto (Adreno 610).

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-277

- **Title:** Polígonos arredondados e morph entre formas
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-275 · Desfoque progressivo, polígonos com morph, layouts e rolagem aninhada](#kb-275)

#### Description

Polígonos arredondados e morph entre formas: a engine desenha retângulos arredondados, elipses, arcos e caminhos, mas não tem polígonos regulares e estrelas com cantos arredondados nem a transição de uma forma para outra. Uma classe de `math` descreve um polígono arredondado: polígono regular de n lados, estrela com a razão do raio interno, círculo, retângulo, pílula e uma lista de vértices do app, com o arredondamento de cada vértice (raio e suavização) e uma rotação. A forma vira um contorno de curvas cúbicas que o caminho da engine preenche e contorna com a franja de um pixel de toda curva, e serve como forma de desenho em `graphics2d`, como forma de um nó da UI (recorte, superfície, borda, anel de foco, sombra, vidro e o toque, que só conta dentro da forma) e como máscara de imagem. Um morph liga duas formas casando os seus cantos e as suas curvas e interpola pelo progresso de 0 a 1, lido na hora do desenho sem montar a UI de novo, então um tween nativo anima a forma (por exemplo o círculo de um botão de gravar que vira estrela). Em Lua, `graphics2d.newPolygon{...}`, a propriedade `shape` dos nós (`{kind = 'star', points = 9, innerRadius = 0.8, rounding = 0.5}`) e `graphics2d.newMorph(start, finish)` com `progress`. Testes: CPU dos contornos (fechados, sem cruzamento, simétricos), do casamento de cantos e do morph nos extremos e no meio, do toque dentro da forma, nada alocado num quadro em que só o progresso muda, GPU com referências em todas as APIs, Lua e um teste do projeto de testes com o código no cartão.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-278

- **Title:** Layouts
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-275 · Desfoque progressivo, polígonos com morph, layouts e rolagem aninhada](#kb-275)

#### Description

Layouts: as linhas e colunas que quebram (`wrap`) ganham `maxItemsPerLine`, que limita quantos filhos vão em cada linha, e o alinhamento das linhas entre si (`alignLines`: `'start'`, `'center'`, `'end'`, `'spaceBetween'`, `'spaceAround'` e `'stretch'`), com a distribuição dentro de cada linha que o `justify` já faz, o crescimento dentro de cada linha e os dois sentidos (linhas que quebram em colunas e colunas que quebram em linhas), cobrindo o que um layout flexível de quebra faz. A `collection` ganha a grade escalonada (os itens de alturas diferentes entram na coluna mais curta, com virtualização, reciclagem, foco, seleção, arrastar e as seções fixas que a grade tem) e janelas de cache separadas à frente e atrás da vista (`cacheAhead` e `cacheBehind`, em comprimentos da vista), que mantêm montadas as células que saíram da tela dentro da janela, para voltar a elas sem montar de novo, no lugar do `prefetch` de um número só. Testes: CPU de cada opção de quebra com os dois sentidos e da escalonada com dez mil itens de alturas variadas (sem buracos, ordem de leitura e de foco estável, nada alocado ao rolar), Lua e testes do projeto de testes no GUI-020 e no GUI-021.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-279

- **Title:** Rolagem aninhada com o resto do gesto e a velocidade certa
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-275 · Desfoque progressivo, polígonos com morph, layouts e rolagem aninhada](#kb-275)

#### Description

Rolagem aninhada com o resto do gesto e a velocidade certa: hoje o dedo vai para a área mais interna que rola no eixo dele e fica nela até soltar, então uma lista dentro de uma página estica no fim em vez de passar o resto do arrasto para a página, e o arremesso que chega ao fim da lista quica ali em vez de seguir na página. Como nos apps nativos, o arrasto que passa do fim da área interna move a área de fora pelo resto, o arremesso que chega ao fim da área interna entrega à área de fora a velocidade que ainda tinha naquele instante, e a área de fora só estica quando ela também chega ao fim. A velocidade do dedo vem de um estimador sobre as amostras recentes do toque com os tempos de cada uma (mínimos quadrados sobre uma janela curta, sem depender da taxa de quadros nem do último quadro), na unidade da área que a recebe e com a escala da UI, para nenhum arremesso parar de repente nem pular. A roda e o trackpad mantêm a regra atual de ficar na área em que o gesto começou até ele parar. Testes: headless de uma lista dentro de uma página (arrasto que passa do fim, arremesso perto do fim, nas duas direções, nos dois eixos, com a área de fora já no fim), do estimador com amostras sintéticas em intervalos irregulares (erro abaixo de 2 % numa velocidade constante), Lua, e um teste de UI no simulador do iOS e no emulador Android.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-280

- **Title:** Plugins sem limite em toda a engine
- **Status:** todo
- **Type:** epic
- **Priority:** medium
- **Complexity:** 9

#### Description

Um plugin acrescenta, muda ou substitui qualquer capacidade da engine, no 2D, no 3D, no núcleo, nas camadas de plataforma, na camada Lua e no tooling, inclusive plugins fechados e comerciais com binários prontos para cada plataforma.

#### Acceptance criteria

- [ ] Todos os cartões deste épico estão em done, com a revisão final do grupo feita item por item.

#### Attachments

- None

### KB-281

- **Title:** Backends substituíveis, parte da auditoria de extensibilidade abaixo
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-280 · Plugins sem limite em toda a engine](#kb-280)

#### Description

Backends substituíveis, parte da auditoria de extensibilidade abaixo: pela regra dos plugins sem limite, um plugin não só acrescenta a uma biblioteca ou a um backend que a Haylen embrulha, mas o substitui inteiro, no 2D e no 3D, atrás da interface da Haylen. Cada um tem uma interface de backend no seu contexto e um registro por nome, em que o backend embutido se registra pelo mesmo caminho que o de um plugin (a parte `enginePlugin` registra o seu antes de o app começar), e o app escolhe um por subsistema na seção `backends` do `haylen.json` (`"backends": {"physics3d": "acme-physics"}`), validada na resolução, com o embutido como padrão e um nome que nenhum plugin listado registra recusado com a frase que nomeia o plugin que falta. A engine garante ao código que usa a API da Haylen, em C++ e em Lua, o mesmo contrato com qualquer backend: os mesmos tipos, opções, eventos, donos e mensagens, as entregas na thread do quadro, os handles que detectam um objeto destruído, o quadro sem alocação e o trabalho pesado fora da thread do quadro, e o que o backend não tem responde `unsupported` com o motivo e aparece nas capacidades do subsistema. A suíte de conformidade de cada interface roda contra o embutido e contra o backend de teste do plugin de demonstração. O Varn, o nlohmann/json e o fast_float são a base fixa da engine e não são backends substituíveis, porque o contrato dos plugins e o JSON que o atravessa são construídos sobre eles. Os backends: a física 2D (Box2D atrás de `physics2d::World`) e a física 3D (Jolt atrás de `physics3d::World`); o mixer de áudio (`audio::Mixer`) e a saída do aparelho (miniaudio, atrás do `port::AudioOutput` que os ports já usam); a forma do texto (HarfBuzz, SheenBidi, libunibreak e BudouX atrás de `text::Layout` e `text::FontFile`) e a rasterização dos glifos (msdfgen atrás de `text::TrueTypeFont`); os decodificadores de imagem (stb_image, libwebp e o EXR atrás do registro de `graphics::Image::decode`), as imagens vetoriais (nanosvg atrás de `graphics::VectorImage`) e os decodificadores de vídeo (os de cada plataforma atrás de `Host::openVideo`, num registro que um decodificador de plugin também usa); o backend da UI (Dear ImGui atrás de `ui`); o renderizador 2D (`graphics2d::Renderer`) e o pipeline de render 3D (`graphics3d::Pipeline`); os dispositivos de GPU (atrás de `gpu::Device` e de `gpu::DeviceFactory`, que um plugin também alcança, além do dispositivo de um port); a navegação (a do 2D atrás de `navigation2d` e a Recast e Detour atrás de `navigation3d`); as operações de polígonos (Clipper2 atrás de `math::Polygon`); o armazém de conteúdo e as fontes de pacotes (`content::ContentManager` e `content::PackSource`); os transportes de rede (o HTTP, os sockets e o TLS do Varn atrás de `haylen::net`); os decodificadores de glTF e de texturas (Draco, meshoptimizer e Basis Universal, atrás dos tratadores de extensões do glTF e dos transcodificadores de textura); e toda outra biblioteca que a engine embrulhe. Testes: CPU da suíte de conformidade de cada interface com o embutido e o backend de teste, pytest da seção `backends`, o plugin de demonstração com um backend de teste por interface em todas as plataformas, e `docs/core/extending.md` com um exemplo por backend.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-282

- **Title:** Auditoria de extensibilidade de toda a engine
- **Status:** todo
- **Type:** task
- **Priority:** medium
- **Complexity:** 8
- **Parent:** [KB-280 · Plugins sem limite em toda a engine](#kb-280)

#### Description

Auditoria de extensibilidade de toda a engine: para cada subsistema (núcleo, cenas e transições, timers, tweens e eventos, plataformas e hosts, ponte e interop nativo, GPU, shaders e a biblioteca de shaders, grafo de render, renderizador 2D e seus passes, texto e fontes, UI, componentes, temas e navegação, acessibilidade, entrada e dispositivos, áudio e seus efeitos, vídeo, assets e seus tipos, formatos de imagem, conteúdo e entrega, localização, conversas, IA, física, navegação, partículas, iluminação, animação, nós, Tiled, espacial e procedural, rede, armazenamento, depuração e ferramentas de desenvolvimento, servidor de desenvolvimento e hot reload, contrato do editor web, camada Lua, seções do `haylen.json`, tooling com backends, ports, comandos, contribuições, etapas de preparo e scaffolds, enquanto o 3D tem os seus pelo item de pontos de extensão do grupo BD) listar o que um plugin consegue acrescentar, mudar ou substituir hoje e o que não consegue, incluindo a substituição inteira de cada biblioteca e backend que a engine embrulha pelo item Backends substituíveis deste grupo, com o ponto de extensão que falta em cada caso, desenhado do jeito convencional. Pronto quando a lista está neste grupo, item por item, cada um com a API, os testes e a documentação que precisa. A auditoria cobre também o que um plugin de webview precisa da engine: posicionar uma vista nativa por um retângulo da app, uma camada sobreposta no Windows e no Linux, o COM de thread única no Windows e janelas transparentes que mantêm janelas filhas.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] Pronto quando a lista está neste grupo, item por item, cada um com a API, os testes e a documentação que precisa.
- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-283

- **Title:** Binários prontos de plugins em toda plataforma
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-280 · Plugins sem limite em toda a engine](#kb-280)

#### Description

Binários prontos de plugins em toda plataforma: um plugin fechado entrega bibliotecas prontas para cada plataforma e arquitetura (frameworks e xcframeworks na Apple, AAR e `.so` no Android, bibliotecas estáticas e dinâmicas no Windows, no Linux e no macOS, e WebAssembly com JavaScript na web), declaradas no `plugin.json`, ligadas pelos backends e verificadas pelo build, sem que o código fonte esteja no plugin. Isso vale também para a parte de engine em C++ (a contribuição `enginePlugin` do grupo BD), entregue como biblioteca estática por fatia do SDK: o build confere cada binário com a fatia do manifesto do SDK (sistema, ambiente, arquitetura, interface binária, toolchain, runtime de C++ e versão da interface da engine) e para com a frase que diz qual fatia falta ou não bate. Na web, a parte de engine é uma biblioteca estática de WebAssembly ligada no build do app, e a parte nativa um módulo JavaScript com o seu WebAssembly. Testes: pytest de cada backend com um plugin só com binários, o plugin de exemplo ligado e rodando em cada plataforma, e `docs/platform/plugins.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-284

- **Title:** Conteúdo nos plugins
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Parent:** [KB-280 · Plugins sem limite em toda a engine](#kb-280)

#### Description

Conteúdo nos plugins: a pasta `content/` de cada plugin, que o pacote leva em `plugins/<id>/content/` e que o app e o próprio plugin alcançam pelo prefixo `@<id>/` em todo caminho de asset (`assets.load('@ocean-kit/models/buoy.glb')` em Lua e o mesmo caminho em C++), com a mesma importação, otimização, proteção das releases, regras de entrega da seção `content` (que aceita caminhos com o prefixo) e recarga a quente do conteúdo do app, venha o plugin da pasta do app, de `path` ou de `git`. Um caminho com o prefixo de um plugin que o app não lista falha com a frase que nomeia o plugin, e as regras de caminhos de assets e do que o pacote leva de um plugin no `AGENTS.md` mudam junto. Testes: CPU do caminho com prefixo e do plugin ausente, pytest da preparação e da release, Lua, projeto de testes na categoria de plugins, `docs/platform/plugins.md` e `docs/content/`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-285

- **Title:** Plugins no playground de um site
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Depends on:** [KB-031 · Suporte 3D e XR](#kb-031)
- **Parent:** [KB-280 · Plugins sem limite em toda a engine](#kb-280)

#### Description

Plugins no playground de um site: o contrato do editor web (`Module.haylen.editor`) ganha o pedido versionado que carrega um plugin no app que roda, com a parte Lua pelo pacote e a parte web pelo módulo ES que a página entrega (por endereço ou por bytes), registrado pelo mesmo contexto de plugin que o loader do site gerado usa, para que um playground sem backend rode qualquer plugin com parte web sem tocar em partes internas do runtime. Testes de página com um plugin de exemplo carregado pelo pedido, e a documentação do contrato em `docs/tools/build.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-286

- **Title:** Plugins que estendem o C++ da engine também no runtime web pré-compilado
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Depends on:** [KB-031 · Suporte 3D e XR](#kb-031)
- **Parent:** [KB-280 · Plugins sem limite em toda a engine](#kb-280)

#### Description

Plugins que estendem o C++ da engine também no runtime web pré-compilado: o runtime carrega em tempo de execução módulos WebAssembly de plugins pela ligação dinâmica do Emscripten (módulo principal e módulos laterais), que o plugin entrega compilados contra o SDK web da mesma versão do runtime, com o erro claro de um módulo de outra versão. Primeiro medir o custo em tamanho e em desempenho do runtime com ligação dinâmica contra o de hoje nos aparelhos modestos. Só entra se o mecanismo oficial do Emscripten resolver de forma limpa e com custo aceitável, sem nenhuma gambiarra. Se não resolver, o item fecha com a lacuna documentada: um plugin que estende o C++ da engine chega à web pelo build do app (`haylen app build --target web`), e o playground roda só as partes Lua e web dos plugins, com os números da medição no item. Testes de página com um plugin C++ de exemplo carregado no playground, e a documentação em `docs/platform/plugins.md` e `docs/tools/build.md`.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-287

- **Title:** Revisar este grupo inteiro no fim, item por item, conferindo que cada pedido está feito, testado e documentado
- **Status:** todo
- **Type:** task
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-280 · Plugins sem limite em toda a engine](#kb-280)

#### Description

Revisar este grupo inteiro no fim, item por item, conferindo que cada pedido está feito, testado e documentado.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-288

- **Title:** Documentação final e repositório sem passado
- **Status:** todo
- **Type:** epic
- **Priority:** low
- **Complexity:** 9

#### Description

A revisão final do `README.md`, de `docs` e do `AGENTS.md`, para que uma pessoa ou uma IA ache cada coisa a partir do `AGENTS.md`, e nenhum arquivo do repositório guarda o passado.

#### Acceptance criteria

- [ ] Todos os cartões deste épico estão em done, com a revisão final do grupo feita item por item.

#### Attachments

- None

### KB-289

- **Title:** README.md final, revisto quando todo o resto estiver pronto
- **Status:** todo
- **Type:** docs
- **Priority:** low
- **Complexity:** 3
- **Parent:** [KB-288 · Documentação final e repositório sem passado](#kb-288)

#### Description

`README.md` final, revisto quando todo o resto estiver pronto: inglês simples, frases curtas e fáceis, sem frases complexas, e ainda profundo e técnico, apresentando a Haylen como ela é no fim do projeto.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-290

- **Title:** Documentação completa em docs
- **Status:** todo
- **Type:** docs
- **Priority:** low
- **Complexity:** 3
- **Parent:** [KB-288 · Documentação final e repositório sem passado](#kb-288)

#### Description

Documentação completa em `docs`: toda capacidade da engine, do 2D, do 3D, da camada Lua, dos plugins e do tooling com a sua página e exemplos completos em `.md`, a árvore inteira revista do índice até cada página, e a prova de que uma pessoa ou uma IA acha cada coisa a partir do `AGENTS.md` pelo índice de `docs`, sem ler o código.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-291

- **Title:** Revisão final do AGENTS.md, do KANBAN.md, do README.md, de docs, dos comentários e de todo arquivo do…
- **Status:** todo
- **Type:** task
- **Priority:** low
- **Complexity:** 5
- **Parent:** [KB-288 · Documentação final e repositório sem passado](#kb-288)

#### Description

Revisão final do `AGENTS.md`, do `KANBAN.md`, do `README.md`, de `docs`, dos comentários e de todo arquivo do repositório tirando qualquer registro do passado: listas do que existia, comparações de antes e depois, mudanças de API, nomes que o código não tem, histórico e notas datadas, deixando só o que existe no fim do projeto, de forma simples, objetiva e limpa.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-292

- **Title:** Montar os dados de instância do renderizador 3D em lote
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Etapa: Fundações. Os dados de instância do renderizador 3D (matrizes, cores e dados próprios de cada instância) são montados em lote pelas mesmas lanes SIMD do `math::MatrixBatch` (KB-034), sem chamada por objeto, assim que o renderizador 3D define o formato das instâncias. Depende do renderizador 3D.

A complexidade é uma estimativa provisória.

#### Acceptance criteria

- [ ] A montagem das instâncias usa as lanes SIMD com o caminho escalar de referência, com teste de paridade e um caso de benchmark.
- [ ] Um quadro que desenha o mesmo que o anterior não aloca nada na montagem.

#### Attachments

- None

### KB-293

- **Title:** Modo do mouse da janela: normal, oculto, travado, preso e preso oculto
- **Status:** done
- **Type:** feature
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-11-25
- **Progress:** No `main` (`09a8523f9`, com o INP-002 em `69f937563`). A execução completa 45699086982 passou em todos os jobs com o projeto de testes, os SDKs e os testes de UI da Apple, do Android e do Windows. O único job que falhou foi o dos testes de UI do Mac, pelos cliques do Mac Catalyst, que o [KB-329](#kb-329) corrige. O travamento do ponteiro do iPad e do Mac Catalyst segue pelo UIKit e pela resposta do sistema, e o KB-329 o mantém.

#### Description

O mouse da janela tem um modo, com os termos comuns das engines: `window.setMouseMode(mode)` em Lua e `platform::Window::setMouseMode` em C++, e `window.mouseMode()` diz o modo atual. Os modos são `normal` (cursor visível e livre), `hidden` (cursor escondido e livre), `locked` (cursor escondido e travado, com o movimento relativo, para câmeras em primeira pessoa e paddles), `confined` (cursor visível e preso dentro da janela) e `confinedHidden` (cursor escondido e preso, para um cursor que o app desenha, como na estratégia com rolagem pela borda). É a única API do cursor e do mouse travado. A resposta é um `platform::SystemAnswer`, e a janela só muda de modo quando a plataforma concede. Desktops: o modo relativo e o grab do SDL, que soltam quando a janela perde o foco e voltam quando ela o recebe. Web: `hidden` pelo cursor do canvas e `locked` pelo Pointer Lock, que só começa com um gesto da pessoa, e os modos presos respondem `unsupported`. iPad e Mac Catalyst com ponteiro: `hidden` pelo estilo do ponteiro e `locked` pelo `prefersPointerLocked`, com a resposta do sistema. iPhone, Apple TV, visionOS e Android: só `normal`.

#### Acceptance criteria

- [x] Os cinco modos funcionam no macOS, no Windows e no Linux, e a web, o iPad, o Mac Catalyst, o iPhone, a Apple TV, o visionOS e o Android respondem como a descrição diz, com frases claras.
- [x] O modo é a única API do cursor e do mouse travado em todo o repositório.
- [x] Testes de engine, testes Lua, um seletor de modo no teste INP-002 do projeto de testes e a referência em `docs/lua-api/window.md`.

#### Attachments

- None

### KB-294

- **Title:** O teclado do Android não mostra sugestões num campo de texto do app
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-25
- **Progress:** Pronto (`5b194d126`): a engine pede ao Android nenhuma sugestão quando a correção está desligada e pede a correção quando o campo a quer, e a documentação diz que alguns teclados, como o Gboard, mostram a sua faixa mesmo assim. O teste de UI `TextInputTests` passou no emulador Pixel 10a, 5 de 5, e confere pelo `dumpsys input_method` que o campo de endereço manda `NO_SUGGESTIONS` sem `AUTO_CORRECT` e que a área de texto com correção do GUI-005 manda `AUTO_CORRECT` sem `NO_SUGGESTIONS`.

#### Description

No emulador com o Gboard, a faixa de sugestões do teclado ainda aparece nos campos de texto do app, mas o campo nativo que edita fica escondido e nunca prevê, completa nem corrige texto, e a correção só vale com `autocorrect`. O campo nativo do Android pede ao teclado que não mostre sugestões quando `autocorrect` está desligado, pelos tipos de entrada que o Android oferece para isso.

A complexidade é uma estimativa provisória.

#### Acceptance criteria

- [x] Num campo sem `autocorrect`, o Gboard não mostra a faixa de sugestões, conferido por um teste de UI no emulador.
- [x] Num campo com `autocorrect`, o teclado oferece as sugestões.

#### Attachments

- None

### KB-295

- **Title:** Texto ao longo de caminhos, arcos e curvas 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5

#### Description

O texto segue um caminho: em 2D, um texto ou um texto rico desenha os glifos ao longo de uma `Spline2D`, de um arco ou de um caminho de `graphics2d`, com o alinhamento no caminho, o deslocamento ao longo dele, a distância para fora da curva e o giro de cada glifo pela tangente, sem distorcer o glifo do campo de distância; em 3D, o texto do mundo segue uma `Spline3D` ou um `CurvePath3D` pelos referenciais sem torção. Em C++ e em Lua (`graphics2d.drawTextOnPath` ou uma opção `path` do texto, nos termos comuns das engines), com o mesmo cache de layout do texto, sem alocar num quadro igual ao anterior.

A complexidade é uma estimativa provisória.

#### Acceptance criteria

- [ ] O texto segue arcos, splines e caminhos em 2D, com alinhamento, deslocamento e distância da curva, e em 3D ao longo de uma curva quando o texto 3D existir.
- [ ] Testes de layout headless, capturas comparadas em Metal, Vulkan e WebGPU, um teste no projeto de testes e a referência.

#### Attachments

- None

### KB-296

- **Title:** Texturas HDR carregadas de arquivo no 2D e no 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5

#### Description

Imagens de alto alcance dinâmico viram texturas de ponto flutuante (RGBA16F) em todas as APIs que as amostram, carregadas de `.hdr` (RGBE), de EXR e de KTX2 HDR, para céus e ambientes, luzes e bloom do 2D e o 3D. O formato HDR de cada API vem das tabelas de capacidade da camada da GPU, com a resposta `unsupported` e o motivo onde a API não amostra textura de ponto flutuante filtrada, como no nível portátil quando falta a extensão. Liga-se aos itens de formatos e de assets da camada da GPU do 3D.

A complexidade é uma estimativa provisória.

#### Acceptance criteria

- [ ] Um `.hdr`, um EXR e um KTX2 HDR carregam como textura de ponto flutuante e desenham com valores acima de 1 em Metal, Vulkan, Direct3D, OpenGL, WebGPU e WebGL2 onde a API permite.
- [ ] Testes de decodificação como entrada hostil, com fuzzer, capturas, um teste no projeto de testes e a referência.

#### Attachments

- None

### KB-298

- **Title:** A página web aborta depois que o runtime termina, e o executor dos testes de GPU esconde
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 4
- **Finished:** 2026-11-25
- **Progress:** A execução completa 45675552203 no `main` (`eeb113a58`) passou nos dois shards da web e no job de GPU do Android, sem nenhum aborto da página e com o relatório do executor limpo.

#### Description

Depois que os testes de GPU da web terminam, a página imprime duas vezes `Aborted(Assertion failed: native function strerror called after runtime exit)`, e o executor relata sucesso mesmo assim. Alguma coisa chama `strerror` depois que o `main` retorna. Achar quem chama na raiz e corrigir, e fazer o executor dos testes da web falhar com qualquer abort, com uma frase clara.

A complexidade é uma estimativa provisória.

#### Acceptance criteria

- [ ] Nenhum abort depois do fim do runtime nos testes de GPU da web, com a causa corrigida.
- [ ] O executor dos testes da web falha quando a página aborta, com um teste do tooling que prova isso.

#### Attachments

- None

### KB-299

- **Title:** O foco pedido por uma GUI não tira o foco que a pessoa já deu
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 4
- **Finished:** 2026-11-25
- **Progress:** A execução completa 45675552203 no `main` (`eeb113a58`) passou nos testes da engine de Linux, macOS e Windows, com o teste `TextInputTest.KeepsTheFieldThatAClickChoseBeforeTheFocusThatTheGuiAskedFor`.

#### Description

Um campo com `focus` recebe o foco cerca de 0,8 s depois que a GUI aparece, e esse foco atrasado tira o foco de um campo que a pessoa já clicou ou tocou nesse meio tempo, como os testes de UI do Windows mostraram. O foco pedido pela GUI vale só enquanto a pessoa ainda não escolheu outro controle, como nos toolkits nativos, e chega no primeiro quadro em que a GUI está pronta.

A complexidade é uma estimativa provisória.

#### Acceptance criteria

- [ ] Um clique ou toque num campo antes do foco pedido mantém o foco nesse campo, conferido por um teste de engine.
- [ ] O foco pedido continua chegando quando a pessoa não escolheu nada.

#### Attachments

- None

### KB-300

- **Title:** A tecla segurada no Windows repete no ritmo do sistema
- **Status:** done
- **Type:** bug
- **Priority:** medium
- **Complexity:** 4
- **Finished:** 2026-11-25
- **Progress:** A execução completa 45675552203 no `main` (`eeb113a58`) passou nos testes e nos apps do Windows, depois dos 3021 testes e dos 7 testes de UI no Windows 11 da Azure.

#### Description

No Windows a engine ignora as repetições de tecla do sistema e usa a repetição do Dear ImGui, que repete no máximo uma vez por quadro, então um Backspace segurado apaga mais devagar quando os quadros ficam lentos e não segue o atraso e a taxa que a pessoa configurou no sistema. A repetição de uma tecla segurada segue as repetições que o sistema manda em cada plataforma, e a UI aplica cada uma.

A complexidade é uma estimativa provisória.

#### Acceptance criteria

- [ ] Um Backspace segurado apaga no ritmo do sistema em quadros lentos e rápidos, conferido por um teste de engine e pelo teste de UI do Windows.
- [ ] As outras plataformas seguem o ritmo dos seus sistemas da mesma forma.

#### Attachments

- None

### KB-301

- **Title:** A tela de erro expõe os seus elementos aos leitores de tela no Windows
- **Status:** done
- **Type:** bug
- **Priority:** medium
- **Complexity:** 3
- **Finished:** 2026-11-25
- **Progress:** A execução completa 45675552203 no `main` (`eeb113a58`) passou nos testes de UI do Windows, da Apple e do Android, depois da leitura da tela de erro pela UI Automation no Windows 11 da Azure.

#### Description

No Windows a tela de erro não aparece na árvore de acessibilidade, então um leitor de tela e os testes de UI não leem a mensagem, o arquivo, a linha nem os botões. A tela de erro descreve os seus elementos como toda GUI, em todas as plataformas.

A complexidade é uma estimativa provisória.

#### Acceptance criteria

- [ ] A mensagem, o local e os botões da tela de erro aparecem na árvore de acessibilidade no Windows e nas outras plataformas, conferido por um teste de engine e um teste de UI.

#### Attachments

- None

### KB-302

- **Title:** A descoberta dos testes do Linux deixa um arquivo na pasta `engine/tests`
- **Status:** done
- **Type:** bug
- **Priority:** medium
- **Complexity:** 2
- **Finished:** 2026-11-25
- **Progress:** A execução completa 45675552203 no `main` (`eeb113a58`) passou nos testes do Linux e no teste do repositório que impede a descoberta de trabalhar nos fontes.

#### Description

O CMake 4.2 da imagem Ubuntu da CI escreve `cmake_test_discovery_<hash>.json` em `engine/tests/` quando descobre os testes com `gtest_discover_tests`, que trabalha na pasta dos fontes, e deixa o arquivo lá. Num checkout que depois roda o pytest, `test_file_names` falha por causa dele. O CMake 4.4 do macOS não faz isso, e a CI não chega a ver o arquivo. O esperado é que a descoberta trabalhe só na pasta do build, sem escrever nada nos fontes.

#### Acceptance criteria

- [ ] Uma build do Linux com o CMake da imagem da CI não deixa nenhum arquivo novo em `engine/tests/`.
- [ ] A descoberta dos testes continua achando todos os testes dos dois programas.

#### Attachments

- None

### KB-303

- **Title:** Login simulado pelo httpbin no app de fotos, no lugar do plugin sign-in do Tiny Island
- **Status:** done
- **Type:** refactor
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-24
- **Progress:** O plugin saiu do Tiny Island, com o botão, os textos e o som que só ele usava (`cfe65f7b4`), e o `AGENTS.md` diz que as dependências do repositório são só as da engine e dos testes e que os plugins locais dos samples usam só as APIs de cada plataforma. O app de fotos entra pelo perfil numa folha com e-mail e senha que manda JSON para o httpbin, com os erros de senha, status, rede e tempo esgotado e o botão de sair (`90bca3563`), provado no player sem cabeça com e sem rede. No Chromium sem janela, em tamanho de celular e de tela larga, a folha aparece certa em cada estado, com o botão mantendo a largura enquanto entra (`48ef48b6e`), e as chamadas ao httpbin passam da página com a resposta de origem cruzada.

#### Description

Este repositório guarda só a engine. Plugins ficam nos repositórios deles, e aqui ficam apenas os plugins de teste do projeto de testes, que provam o próprio sistema de plugins. O Tiny Island carrega o plugin local `sign-in`, que entra com uma conta por uma biblioteca de identidade de terceiros no Android e pelo script desse serviço na web. O plugin sai do sample inteiro, com o botão de entrar da tela de configurações, os textos dele e tudo o que o cita. O login que o dono pediu é só uma simulação num app: o sample `photo-social` ganha uma tela de entrar, com e-mail e senha, que manda as credenciais em JSON para `https://httpbin.org/post` pela API HTTP da engine, mostra a conta que voltou e mostra os erros de rede, de tempo esgotado e de status, como o `401` de `https://httpbin.org/status/401`. O `AGENTS.md` passa a dizer que um sample não carrega plugins, exceto os plugins de teste do projeto de testes.

#### Acceptance criteria

- [x] O Tiny Island não tem a pasta `plugins/` nem a seção `plugins` no `haylen.json`, e nada do repositório cita o plugin `sign-in` do sample.
- [x] O `AGENTS.md` e a documentação dizem que só o projeto de testes carrega plugins, que são os de teste do sistema de plugins.
- [x] O app de fotos entra e sai da conta pelo httpbin em todas as plataformas, a web inclusive, e mostra cada erro com uma frase clara.
- [x] O Tiny Island continua rodando no player sem cabeça e passa nos testes do repositório.

#### Attachments

- None

### KB-304

- **Title:** Refatoração completa da IDE do playground do site, com tudo funcionando até o debug completo
- **Status:** todo
- **Type:** task
- **Priority:** medium
- **Complexity:** 7
- **Depends on:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

O playground do site, que edita e roda apps no navegador sem backend pelo runtime web pré-compilado e pelo contrato do editor (`Module.haylen.editor`), passa por uma revisão completa no navegador: tudo o que não funciona ou funciona pela metade vira um cartão deste quadro, e a IDE do playground é refatorada por inteiro para que tudo funcione: o editor de código, a árvore do projeto, os assets, a execução, a recarga, o console, o inspetor, as estatísticas, os erros e o debug completo do Lua, com pontos de parada, condições, passos, pilha, variáveis e avaliações, com os plugins do [KB-285](#kb-285) e do [KB-286](#kb-286). A IDE é pensada para a Haylen como ela é na versão final: segue só o runtime e o contrato do editor atuais, sem compatibilidade com versões antigas da engine, do runtime ou do contrato, sem caminhos paralelos e sem código guardado do jeito de antes, e o que não serve mais é refeito. O que faltar na engine, no runtime web ou no contrato do editor muda aqui, e o que é do site muda no repositório dele. Hoje uma página da web tem uma linha de execução só e não pode parar no meio do código, então o depurador da engine guarda ali só os pontos de log. Para parar de verdade num ponto de parada há caminhos como rodar o módulo no worker do modo Worker e esperá-lo com `SharedArrayBuffer` e `Atomics.wait`, que pede os cabeçalhos de isolamento de origem no site, ou suspender o WebAssembly pelo JSPI, que ainda não existe em todos os navegadores. O dono decidiu a regra: um recurso que não existe em todos os navegadores ou não entra, ou funciona só nos navegadores que o têm, pela detecção do recurso em cada navegador, e os outros mostram com uma frase clara o que falta ali, como parar só nos pontos de log. Como a IDE carrega tudo localmente, ela confere uma vez, ao abrir, cada recurso de que depende, guarda o resultado num só lugar da IDE e desenha a partir dele: o que o navegador suporta funciona, e o que ele não suporta aparece desabilitado, com uma dica curta e objetiva ao passar o mouse ou ao tocar ou clicar. O dono decidiu que este trabalho começa só depois que o 3D estiver pronto por inteiro.

#### Acceptance criteria

- [ ] A revisão está feita no navegador, com cada problema achado registrado num cartão deste quadro.
- [ ] O playground edita, roda, recarrega e mostra os erros de todos os samples de navegador, com os plugins com parte web, sem nada pela metade.
- [ ] A IDE confere os recursos do navegador uma vez ao abrir, num só lugar, e todo controle de um recurso que falta fica desabilitado com a sua dica curta ao passar o mouse, tocar ou clicar.
- [ ] Nada na IDE, no runtime web ou no contrato do editor mantém compatibilidade com versões antigas.
- [ ] O debug completo funciona na IDE em cada navegador que tem o recurso que ele usa, e os outros dizem com uma frase clara o que falta, como a doc também diz.
- [ ] Os testes de página do site e da engine provam cada fluxo do editor.

#### Attachments

- None

### KB-305

- **Title:** No navegador de desktop com tela de alta densidade, o canvas fica preso no tamanho da janela do haylen.json
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 4
- **Finished:** 2026-11-25
- **Progress:** A execução completa 45675552203 no `main` (`eeb113a58`) passou na verificação `canvas-check` dos dois shards da web.

#### Description

Com `devicePixelRatio` 2 e uma janela de navegador de desktop, o canvas ganha o estilo `width: 1280px; height: 820px`, que é o tamanho de `window` do `haylen.json`, e nunca acompanha a página: numa página de 1440×900 o app desenha só os 1280×820 do canto, o resto fica branco, e mudar o tamanho da página não muda nada. Com a densidade 1 e num celular o canvas enche a página e acompanha as mudanças. Deve atingir todo app num Mac com tela Retina. A causa provável é a janela do SDL3 no Emscripten criada com `SDL_WINDOW_HIGH_PIXEL_DENSITY` (`engine/src/platform/sdl/Window.cpp`), que escreve o tamanho CSS no elemento e passa por cima do `100vw` e do `100dvh` do `loader.css`, então o `ResizeObserver` da página nunca vê a mudança. Achado no Chromium sem janela ao conferir o login do app de fotos; as capturas `wide-resize-start.png` e `wide-resize-after.png` ficaram fora do repositório.

#### Acceptance criteria

- [ ] Em qualquer densidade e tamanho de página, o canvas enche a página e acompanha cada mudança de tamanho, no WebGPU e no WebGL2.
- [ ] Um teste de página com densidade 2 numa janela de desktop prova isso e falha sem a correção.

#### Attachments

- None

### KB-306

- **Title:** Um toque ou clique instantâneo num campo às vezes não começa a edição na web
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-11-25
- **Progress:** A execução completa 45675552203 no `main` (`eeb113a58`) passou nos testes da engine e na verificação de página `text-input-check`.

#### Description

No navegador, um toque instantâneo no campo de senha enquanto o campo de e-mail editava pôs o foco no input da senha, mas nada do que se digitou chegou nele, e um clique instantâneo do mouse no campo de senha depois de um login recusado também não começou a edição. Com o dedo ou o botão segurado por 120 ms funcionou sempre. Além disso, digitar logo depois do toque perdeu o primeiro caractere até o campo levar cerca de um segundo para pegar o foco, o que lembra o foco atrasado do [KB-299](#kb-299). O esperado é que um toque ou clique de qualquer duração comece a edição no mesmo quadro e que a primeira tecla depois dele chegue ao campo.

#### Acceptance criteria

- [ ] Um aperto e uma soltura que chegam no mesmo quadro, pelo toque ou pelo mouse, começam a edição do campo tocado, também com outro campo editando antes.
- [ ] A primeira tecla digitada logo depois do toque chega ao campo.
- [ ] Testes da engine sem cabeça e um teste de página provam os dois casos e falham sem a correção.

#### Attachments

- None

### KB-307

- **Title:** Na web, o canvas do modo de página não acompanha a mudança de densidade da tela
- **Status:** done
- **Type:** bug
- **Priority:** medium
- **Complexity:** 3
- **Finished:** 2026-11-25
- **Progress:** A execução completa 45675552203 no `main` (`eeb113a58`) passou na verificação `canvas-check`, que segue a densidade nos modos de página, de troca para o WebGL2 e Worker.

#### Description

Quando a janela do navegador vai para uma tela de outra densidade, o modo de página mantém a densidade antiga no drawable, porque o tamanho CSS não muda e nada avisa a engine. O modo Worker já observa `matchMedia("(resolution: …dppx)")`. O Chromium sem janela não dispara essa media query nem o `resize` quando o fator de escala muda pelo protocolo de depuração, então a prova automática passa por uma verificação de página que entrega à página uma media query de resolução controlada pelo teste.

#### Acceptance criteria

- [ ] O modo de página acompanha cada mudança de densidade como o modo Worker, pelo mesmo código da página.
- [ ] Uma verificação de página automática prova a mudança e falha sem a correção.

#### Attachments

- None

### KB-308

- **Title:** Conferir na web um app com window.resizable falso
- **Status:** done
- **Type:** task
- **Priority:** medium
- **Complexity:** 2
- **Finished:** 2026-11-25
- **Progress:** A execução completa 45675552203 no `main` (`eeb113a58`) passou na verificação `canvas-check` com o app de `"resizable": false`.

#### Description

O SDL só muda o tamanho do drawable do canvas quando a página muda de tamanho se a janela pode mudar de tamanho. Falta conferir como um app com `window.resizable` falso aparece e acompanha a página na web, e corrigir o que estiver errado.

#### Acceptance criteria

- [ ] Um app com `window.resizable` falso enche a página e acompanha cada mudança de tamanho na web, ou a documentação diz o que ele faz ali e por quê, com uma verificação de página que prova o comportamento.

#### Attachments

- None

### KB-309

- **Title:** Os shards do sanitizer de endereços perdem a máquina da CI
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 4
- **Finished:** 2026-11-25
- **Progress:** A execução completa 45675552203 no `main` (`eeb113a58`) passou nos três shards do sanitizer de endereços, o shard 3 incluído, e nenhum shard perdeu a máquina.

#### Description

Na execução completa 45537704137, dois shards do job `Sanitizers (address)` perderam a máquina no meio: o 1/3 com "runner has received a shutdown signal" e o 3/3 com "The hosted runner lost communication with the server", sem log nenhum, e o aviso do GitHub cita falta de CPU ou de memória como causa possível. Um stream viu antes a ligação de `haylen-tests` com o sanitizer de endereços morrer por falta de memória num Docker de 7,7 GB. O esperado é achar a causa e resolvê-la na raiz, como uma ligação que cabe na memória da máquina, sem repetir o job até passar.

#### Acceptance criteria

- [ ] A causa está achada pelos logs e pelo uso de memória e de CPU dos shards.
- [ ] Os três shards do sanitizer de endereços passam em execuções completas seguidas sem perder a máquina.

#### Attachments

- None

### KB-310

- **Title:** O haylen.json só exige o que a engine e a plataforma realmente precisam
- **Status:** done
- **Type:** fix
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-25
- **Progress:** Pronto em cinco commits: a categoria e a versão são opcionais (`f1f64c102`, `06d1f4086`); sem nome, o app é "Haylen App" na engine e nas ferramentas, de uma fonte só, e `haylen-app` onde a pasta não dá uma palavra (`32b066af3`); sem identificador, as ferramentas geram `local.<pasta><8 hexadecimais do caminho>` e o gravam na cópia do `haylen.json` do build, e só os aparelhos da Apple, os builds Release, os pacotes e as chaves de conteúdo pedem um identificador real (`7f44a3af0`); e a pasta `source/` num app C++ sem Lua vira um aviso (`9db414751`). O que continua exigido são contradições no próprio arquivo, arquivos citados que não existem e regras das plataformas. Passaram os 3014 testes da engine e os 544 das ferramentas.

#### Description

Hoje `haylen app run` recusa um app sem `category` no `haylen.json`, mesmo só para rodar num aparelho, como aconteceu com um app do dono rodando num iPhone. Nem as engines grandes nem as plataformas exigem uma categoria para rodar um app: o `LSApplicationCategoryType` da Apple, a categoria do Android e as categorias do menu do Linux são opcionais, e só uma entrega na Mac App Store exige a categoria. O dono pediu para tirar toda exigência do `haylen.json` e das ferramentas que a engine não precisa. Cada chave obrigatória e cada validação que recusa um app passam por uma revisão: o que nem a engine nem a plataforma precisam para rodar deixa de ser exigido, com um valor sensato onde a plataforma precisa de um, como as engines grandes fazem; o que só uma loja exige passa a ser exigido só no empacotamento para ela; e o que só a pessoa pode dar continua exigido só no passo que precisa, com o motivo. A categoria é a primeira: sem ela, cada backend deixa de fora a chave da categoria, e só o empacotamento para uma loja que a exige para com uma frase que diz qual chave escrever, em vez de um padrão que rotularia o app errado.

#### Acceptance criteria

- [x] Um app sem `category` prepara, compila e roda em todo alvo, e o projeto gerado não leva nenhuma chave de categoria.
- [x] Um app com `category` continua levando a categoria a cada plataforma.
- [x] Só o empacotamento para uma loja que exige a categoria recusa um app sem ela, com uma frase clara, e um teste prova isso.
- [x] Toda exigência do `haylen.json` e das ferramentas tem o seu veredito registrado: tirada, movida para o empacotamento de uma loja ou mantida com o motivo.
- [x] O esquema, o `haylen new`, a documentação e o `AGENTS.md` dizem que a categoria é opcional.

#### Attachments

- None

### KB-311

- **Title:** Os relatórios de crash mostram a função, o arquivo e a linha dentro da engine em toda plataforma
- **Status:** testing
- **Type:** fix
- **Priority:** high
- **Complexity:** 6
- **Progress:** No `main` em `c916d17dc`. Os SDKs Release compilam a engine com as linhas de cada instrução, o Windows com `/Z7`, e os binários da loja ficam com o mesmo tamanho, byte a byte. Cada build Release guarda os símbolos completos, com a engine, em `symbols/`, e o AAB leva os símbolos nativos ao Google Play. A verificação do Release resolve `haylen::core::Engine::frame` em `Engine.cpp`, linha 332, no Linux, na web, no Android e no simulador do iOS. Ela usa a `pyelftools` para o ELF e o DWARF, o `atos` no dSYM e um leitor do mapa de símbolos na web. A física 3D notou que, no MSVC, as dependências com `cmake_minimum_required` antigo deixam a política CMP0141 em OLD, e então os objetos delas podem não levar informação de depuração no PDB do Release. A execução completa no Windows confere isso.

O tamanho dos SDKs está medido em `docs/tools/build.md`:
  - Linux: de 491 MB para 817 MB;
  - web: de 157 MB para 280 MB;
  - Android: de 3,91 GB para 1,25 GB;
  - macOS: de 194 MB para 326 MB;
  - simulador do iOS: de 186 MB para 522 MB.

Falta a execução completa da CI, com o tamanho de `haylen.lib` no Windows e a verificação dos símbolos pelo DbgHelp.

#### Description

Pelo código, um crash nativo de um app Release não mostra onde foi dentro da engine num serviço de relatórios de crash. Os SDKs Release compilam a engine sem nenhuma informação de depuração, então o dSYM da Apple, os arquivos `.debug` do Android, o PDB do Windows e o mapa de símbolos da web, que o build do app já guarda fora do binário, só cobrem o código do próprio app. Além disso, o projeto Android não leva os símbolos nativos ao Google Play. As engines grandes compilam as bibliotecas do runtime com símbolos, tiram os símbolos do binário que vai para a loja e entregam os arquivos de símbolos completos, o dSYM da Apple e um pacote de símbolos para o Google Play e para o envio aos serviços de crash. A Haylen faz o mesmo: os SDKs Release compilam a engine com as linhas de cada instrução, os binários que vão para a loja continuam sem símbolos, cada build Release guarda os arquivos de símbolos completos, com a engine, numa pasta só e documentada, o AAB leva os símbolos nativos ao Google Play pelo `debugSymbolLevel`, e um plugin de relatórios de crash, como o de um serviço de terceiros no repositório irmão, acha os símbolos num lugar que a engine documenta. A Haylen vai além delas com uma verificação automática, que resolve um endereço da engine num arquivo de símbolos em função, arquivo e linha em cada plataforma.

#### Acceptance criteria

- [ ] Os SDKs Release compilam a engine com as linhas de cada instrução, e o custo de tamanho e de tempo do SDK e da CI está medido.
- [ ] Os binários que vão para a loja continuam sem símbolos, e a verificação de Release continua recusando arquivos de símbolos no produto.
- [ ] Cada build Release guarda os arquivos de símbolos completos, com a engine, numa pasta documentada, em toda plataforma.
- [ ] O AAB do Android leva os símbolos nativos ao Google Play.
- [ ] Um teste resolve um endereço de uma função da engine em função, arquivo e linha no arquivo de símbolos de cada plataforma.

#### Attachments

- None

### KB-312

- **Title:** O haylen test compila o runtime da plataforma desta máquina
- **Status:** done
- **Type:** fix
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-26
- **Progress:** A execução completa 45739096140 no `main` (`29e7221ca`) passou nos três shards do sanitizer de endereços e nos dois do de threads, com o player compilado em cada um.

#### Description

O `haylen test`, que é a verificação de cada commit, compila só os programas de testes, que rodam no host sem cabeça, e nunca compila o runtime de plataforma em `engine/src/platform/sdl/` e nas pastas de cada plataforma. Um erro de compilação ali, como um `Log::error` sem o namespace `core` no `sdl/Host.cpp`, só aparece no build de um SDK ou na CI completa. O esperado é que a verificação de cada commit também compile o runtime da plataforma desta máquina, sem rodar nenhuma janela, para que um commit que quebra o runtime nunca passe.

#### Acceptance criteria

- [x] O `haylen test` compila o runtime e o player da plataforma desta máquina, e um erro de compilação no runtime faz a verificação falhar.
- [x] O tempo extra da verificação está medido e documentado em `docs/tools/testing.md`.

#### Attachments

- None

### KB-313

- **Title:** O app escolhe os aparelhos do iOS em que roda: iPhone, iPad ou os dois
- **Status:** done
- **Type:** feature
- **Priority:** high
- **Complexity:** 4
- **Finished:** 2026-11-26
- **Progress:** No `main` (`261a3baf4`), com a prova do arquivo de um app só de iPhone, que tem `TARGETED_DEVICE_FAMILY = 1`. A execução completa 45739096140 no `main` (`29e7221ca`) passou nos jobs da Apple, nos testes de UI da Apple e em `Format and tooling`.
  - a família de aparelhos;
  - as orientações de cada aparelho;
  - o simulador e o aparelho que o `haylen app run` e o `haylen test --ui` escolhem;
  - uma parada clara para o Mac Catalyst de um app só de iPhone, antes de qualquer build.

A prova do arquivo passou: um app só de iPhone foi preparado em Release sem nenhuma mudança à mão, e o `xcodebuild archive` sem assinatura deu certo, sem nada enviado. O arquivo tem `TARGETED_DEVICE_FAMILY = 1`, `UIDeviceFamily [1]`, as duas orientações de paisagem, nenhuma chave `~ipad` e nenhum `UIRequiresFullScreen`. Falta a execução completa da CI.
  - a família de aparelhos e as orientações de cada aparelho no `Info.plist`;
  - o simulador e o aparelho que o `haylen app run` escolhe;
  - uma parada clara antes de qualquer build para o Mac Catalyst sem `ipad`, por um `check_app` novo do contrato dos backends, que agora é a versão 2.

O `UIRequiresFullScreen` não entra, porque o SDK do iOS 27 o ignora. O `project inspect` mostra o padrão como o padrão do backend. Falta arquivar para a App Store um app só de iPhone, o que o trabalho faz no fim do KB-314, e a execução completa da CI.

#### Description

O backend da Apple fixa o `TARGETED_DEVICE_FAMILY` do iOS em iPhone e iPad e não deixa o app mudá-lo, nem pelo `platforms.apple.buildSettings`, que recusa essa chave. Um app que quer sair só para iPhone, por exemplo para não precisar das capturas de tela do iPad na App Store, tinha que mudar o arquivo do projeto gerado na hora de arquivar, o que se perde no build seguinte. As engines grandes oferecem essa escolha nas configurações do projeto: só iPhone, só iPad ou os dois. A Haylen ganha a chave `platforms.ios.devices` no `haylen.json`, com `iphone` e `ipad` e os dois por padrão, que o backend leva ao `TARGETED_DEVICE_FAMILY`, às chaves de orientação de cada aparelho no `Info.plist`, aos requisitos de tela cheia do iPad e ao destino do simulador que `haylen app run` escolhe. Um app sem iPad que pede um alvo que exige o iPad, como o Mac Catalyst, para com uma frase clara, e o `haylen project inspect` mostra a escolha com a sua origem.

#### Acceptance criteria

- [x] A chave `platforms.ios.devices` aceita `iphone`, `ipad` ou os dois, com os dois por padrão, e está no esquema e na documentação.
- [x] O projeto gerado leva o `TARGETED_DEVICE_FAMILY` e as chaves do `Info.plist` de cada escolha, provado por testes das ferramentas.
- [x] Um app só de iPhone arquiva para a App Store sem nenhuma mudança à mão no projeto gerado.
- [x] Um alvo que contradiz a escolha para com uma frase clara.

#### Attachments

- None

### KB-314

- **Title:** O projeto do app tem controle total sobre o projeto nativo de cada plataforma
- **Status:** done
- **Type:** task
- **Priority:** high
- **Complexity:** 6
- **Finished:** 2026-11-26
- **Progress:** No `main` (`0338f5f21` e `29e7221ca`), com as três camadas aprovadas. A execução completa 45739096140 no `main` (`29e7221ca`) passou em todos os jobs com ele: os testes e os apps do Windows, com o caminho de console e o `MinVersion` do instalador, o Linux, o Android, a web, a Apple e `Format and tooling`. O único job que falhou foi o dos testes de UI do Android, pelo [KB-330](#kb-330).
  - as chaves comuns, com os padrões do esquema, `architectures` e `afterPrepare`;
  - os overrides das seções `platforms`, com conferências que nomeiam os dois donos em vez de recusar;
  - o script `afterPrepare`, que roda depois de cada preparação que escreve o projeto, igual no Debug e no Release, com o conteúdo no digest das entradas.

As chaves do Android, do Windows, do Linux e da web estão como na lista aprovada. O `distribution.md` traz a tabela das restrições que ficam e os motivos. As verificações passaram: 3037 testes da engine com avisos como erros, o formato e 578 testes do pytest. Faltam duas provas:
  - a CI completa, para o caminho de console e o `MinVersion` do instalador, que só compilam no Windows;
  - o arquivo sem assinatura de um app só de iPhone, que está rodando.
  1. As chaves comuns do `haylen.json`.
  2. O override de qualquer configuração pelas seções `platforms`, sem nenhuma chave recusada. Um valor que contradiz outro dono para e nomeia os dois.
  3. O script `platforms.<seção>.afterPrepare` do app, que roda no projeto gerado depois de cada preparação. O digest do script entra no registro da preparação.

As restrições reais continuam com o backend e o motivo vai na documentação: as arquiteturas do SDK, o SDK do alvo, os arquivos montados de `Info.plist` e entitlements, as cenas e a launch screen do iOS, o `configChanges`, o `singleTop` e o `exported` da activity, o OpenGL ES 3, o `compileSdk` e as ferramentas com que o SDK foi feito, o DPI do Windows, e o `config.json` e as opções do Emscripten na web.

As chaves novas:
  - Android: `manifest.activityAttributes`, `manifest.features`, `maxSdkVersion` por permissão, `targetSdkVersion`, `architectures`, `minify` e `gradleProperties`.
  - Windows: `console`, `executableName` e `executionLevel`.
  - Linux: `executableName`.

As travas escondidas que caem:
  - Os valores de Release da Apple deixam de passar por cima dos `buildSettings` do app, menos a remoção de símbolos.
  - As chaves do `Info.plist` do template viram um padrão que o app troca.
  - O `minimumSystemVersion` do Windows vai para o manifesto e o instalador.
  - O `<html lang>` segue o idioma de reserva da `localization`.
  - Um app com `category: game` sai marcado como jogo no Android.

A implementação começa depois dos commits do KB-312, do KB-315 e do KB-313.

#### Description

O dono não quer limitações como a dos aparelhos do iOS do [KB-313](#kb-313). Cada backend tem configurações que ele mesmo controla e que o app não pode mudar, como as `OWNED_SETTINGS` da Apple, as chaves do `Info.plist`, os valores do manifesto do Android, o `build.gradle`, o projeto de desktop e a página da web. Algumas são restrições reais do SDK ou do alvo, e outras são escolhas legítimas do app que hoje ficam presas, como em quais aparelhos ele roda, em quais telas e formatos, se exige tela de toque ou se roda na TV. Cada configuração presa recebe um veredito: é uma restrição real e continua do backend, com o motivo na documentação, ou é uma escolha do app e vira uma chave do `haylen.json` com o nome comum das engines grandes, com o seu teste. A lista completa com os vereditos fica no cartão. O controle total vem em três camadas, como nas engines grandes e mais simples que nelas: as escolhas comuns são chaves do `haylen.json` com nomes conhecidos; toda configuração, inclusive as que hoje o backend recusa, pode ser mudada pelas seções `platforms` do app, e a ferramenta confere a consistência e para com os dois donos nomeados quando um valor contradiz outro, em vez de proibir a chave; e, para o que nenhuma chave cobre, um gancho do app roda depois de cada preparação sobre o projeto gerado, entra no resumo da preparação para que o projeto continue determinístico e aparece no `haylen project inspect`, ao lado da troca de arquivos inteiros pelo `files` que já existe.

#### Acceptance criteria

- [x] Toda configuração que cada backend controla está listada com o seu veredito.
- [x] Toda escolha legítima do app vira uma chave do `haylen.json` com teste e documentação, em cartões próprios quando for grande.
- [x] Toda configuração do projeto nativo pode ser mudada pelo app, conferida contra as outras, e um valor que contradiz outro para com os dois donos nomeados.
- [x] Um gancho do app roda depois de cada preparação, entra no resumo da preparação e tem teste e documentação.
- [x] A documentação diz por que cada configuração que continua presa não pode mudar.

#### Attachments

- None

### KB-315

- **Title:** O player gera o mesmo identificador quando roda direto uma pasta sem identificador
- **Status:** done
- **Type:** fix
- **Priority:** medium
- **Complexity:** 2
- **Finished:** 2026-11-26
- **Progress:** No `main` (`e1fdf553b` e `53db97399`), com uma regra só para todo pacote sem `identifier`: `local.`, as letras da última parte do local e 8 dígitos hexadecimais do BLAKE2b do local inteiro. O local de cada tipo de pacote: A execução completa 45768153154 no `main` (`e93adbd43`) passou em todos os jobs.
  - uma pasta ou zip no disco: o caminho resolvido;
  - um pacote lançado: a opção nova `address` do `haylen.launch`;
  - um projeto do editor web: a origem da página com o `storageNamespace`;
  - os outros pacotes na memória: o local que quem os cria informa.

Um pacote sem identificador e sem local para o app com a frase que pede para construir de novo com `haylen app build`. As telas de "parado" e "faltando" não abrem armazenamento. Os testes da engine, do Lua e das ferramentas leem os mesmos casos. Os 3047 testes da engine passam, também com os dois sanitizers, junto com as verificações de página da web e do editor. Falta a execução completa da CI.

#### Description

Um app sem `identifier` que roda pelo `haylen app run` recebe o identificador gerado da pasta, mas a mesma pasta rodada direto no player, com `haylen --dev <pasta>`, usa o padrão `com.haylen.app` da engine. Assim, dois apps rodados direto no player dividem o armazenamento. O esperado é que o player gere o mesmo identificador que as ferramentas geram a partir da pasta, de uma regra só, para que nenhum app divida o identificador com outro em nenhum jeito de rodar.

#### Acceptance criteria

- [x] Uma pasta sem `identifier` tem o mesmo identificador no player e no `haylen app run`, por uma regra só, com um teste da engine e um das ferramentas.

#### Attachments

- None

### KB-316

- **Title:** No Wayland, a linha de quadros não trava quando a tela apaga ou a janela some
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-11-26
- **Progress:** Funciona em Docker, com um app que conta por segundo os updates, os desenhos, os ticks de um timer e as respostas HTTP: No `main` em `17593015f`. O teste `FrameCallbackGateTest.PlaysEveryFrameAtACallbackOfASlowCompositor` cobre o compositor de 33 Hz. Os 3049 testes da engine passam no Mac e os 3041 no Linux. A execução completa 45768153154 no `main` (`e93adbd43`) passou em todos os jobs.
  - Sway, com Vulkan e GL: com a saída desligada ou a área de trabalho escondida, os desenhos param e o resto continua. Os desenhos voltam no primeiro segundo.
  - Mutter, com GL: quando a janela fica coberta, o Mutter manda `suspended`, e os desenhos param enquanto o resto continua.
  - Mutter, com Vulkan: o Mutter sem tela para de mostrar qualquer cliente Vulkan depois de cerca de 1 s, e o app continua rodando sem desenhar.
  - Weston, com Vulkan e GL: quando as telas dormem, os desenhos param e o resto continua.
  - X11: igual a antes.

Os 3040 testes da engine passam no Linux. Num compositor que redesenha a cerca de 33 Hz, o timer fazia updates a mais. Agora o timer só começa quando os avisos de quadro ficam parados por um quarto de segundo, e enquanto os avisos chegam, cada update segue um aviso.
  - o Sway sem tela, onde desligar e religar a saída para e devolve os avisos;
  - o Mutter sem tela, que manda `suspended` quando a janela é minimizada;
  - o Weston, onde a tela apagada para os avisos.
  - Os quadros que apresentam seguem os avisos de quadro da superfície, e a engine só apresenta depois que o aviso da última apresentação chegou, então nunca espera dentro da swapchain.
  - Enquanto nenhum aviso chega, um timer no ritmo de janela escondida roda os quadros sem apresentar, como no macOS.
  - Onde o compositor manda o estado `suspended`, a apresentação para na hora.
  - Os avisos são lidos pela libwayland-client que o SDL já carrega, sem dependência nova.

#### Description

No Linux com Wayland, o Weston apaga as telas depois de cinco minutos parado, e enquanto a tela está apagada o compositor não manda os avisos de quadro à janela. A swapchain do Vulkan, pelo comportamento do Mesa, então trava a linha de quadros até o próximo aviso, e com ela os timers, a rede, o áudio controlado pelo app e tudo o que roda no quadro. O `AGENTS.md` diz que a linha de quadros nunca trava. No macOS a engine já resolve o mesmo caso: com a janela escondida ou coberta, os quadros vêm de um timer num ritmo baixo e nada é apresentado. A Haylen faz o mesmo no Wayland: quando o compositor diz que a janela está suspensa ou não manda o aviso de quadro, a engine para de apresentar e roda os quadros por um timer no ritmo de janela escondida, e volta a apresentar quando os avisos voltam, sem esperar dentro da swapchain. Achado no Weston de uma máquina Linux com NVIDIA T4, que só passou com `--idle-time=0`.

#### Acceptance criteria

- [x] Com a tela apagada ou a janela suspensa no Wayland, a linha de quadros continua rodando os timers e a rede sem apresentar, e volta a apresentar quando a janela volta.
- [x] Um teste numa máquina Linux com Wayland prova isso com o tempo de espera normal do Weston.
- [x] A documentação do ritmo dos quadros diz o que acontece no Wayland.

#### Attachments

- None

### KB-317

- **Title:** O Vulkan devolve a memória de GPU que sobra depois de uma rajada de cargas
- **Status:** done
- **Type:** performance
- **Priority:** medium
- **Complexity:** 4
- **Finished:** 2026-11-26
- **Progress:** No `main` (`03b47eccc`). No Galaxy A14 5G, a memória gráfica volta a 53 a 55 MB depois de liberar as texturas, quando antes ficavam 202 MB presos. A execução completa 45739096140 no `main` (`29e7221ca`) passou nos testes de GPU do Windows, do Android e do Linux, na web e nos testes de UI da Apple, o do tvOS incluído. A falha anterior do tvOS não vem do trim e está no [KB-332](#kb-332).
  - o Direct3D 11 e o 12 no Windows;
  - o Vulkan e o OpenGL ES do Android;
  - os dois shards da web;
  - o Linux, os sanitizers e todas as fatias da Apple.

O teste do teclado do sistema no tvOS passou nela. A falha dele na rodada anterior ainda vai ser investigada, com e sem o trim.
  - antes das cargas: 45 MB;
  - com as texturas PNG carregadas: 267 MB, e depois de liberadas e do trim: 53 a 55 MB;
  - com as JPEG carregadas: 127 a 129 MB, e depois: 53 a 55 MB.

Antes da correção, cada carga deixava 202 MB presos. A primeira CI do branch `device-trim` achou dois defeitos, já corrigidos: o pedaço do anel que dividia o bloco das imagens e um nome repetido no teste. Falta a execução completa 45728377784, que roda o Direct3D 11 e o 12 de verdade, e a causa de uma falha do teste do teclado do sistema no tvOS.
  - o Metal e o dispositivo nulo;
  - o contrato `gpu::Device::trim()`;
  - a regra do `graphics::Device`, que faz o trim quando os bytes que sobram param de crescer por 2 segundos;
  - o aviso de memória baixa;
  - o `debug.stats`;
  - os testes.

#### Description

No Galaxy A14 5G, o dispositivo Vulkan fica com cerca de 200 MB de memória de GPU depois de uma rajada de cargas de texturas, mesmo depois de liberar as texturas, enquanto o OpenGL ES do Galaxy Tab A7 Lite devolve a memória. A causa provável são os blocos do alocador de memória que ficam vazios e os pedaços do anel de envio que crescem até o pico e nunca encolhem. As engines grandes devolvem os blocos vazios depois de um tempo e quando o sistema avisa que a memória está baixa. A Haylen faz o mesmo, sem custo no quadro que só desenha o que o quadro anterior desenhou.

#### Acceptance criteria

- [x] Depois de uma rajada de cargas e da liberação das texturas, a memória de GPU do Vulkan volta perto do que era antes, medida num celular modesto.
- [x] Um aviso de memória baixa do sistema devolve na hora os blocos vazios e os pedaços do anel de envio que sobram.
- [x] Um teste do dispositivo prova que os blocos vazios saem e que o quadro sem mudança não aloca nada.

#### Attachments

- None

### KB-318

- **Title:** A mensagem de aviso do áudio não repete o texto de erro da biblioteca de áudio
- **Status:** done
- **Type:** fix
- **Priority:** medium
- **Complexity:** 2
- **Finished:** 2026-11-26
- **Progress:** No `main` (`4be0cf4ee`). A execução completa 45739096140 no `main` (`29e7221ca`) passou nos testes da engine de todos os sistemas e em `Format and tooling`, com o `EngineMessagesTest`.

#### Description

O aviso de quando o dispositivo de áudio não abre cita o texto de erro da biblioteca de áudio, como "Unknown error" e "Failed to open backend device". A regra das mensagens do `AGENTS.md` diz que nenhuma mensagem da engine tem palavras de uma biblioteca que ela usa. O aviso passa a dizer, com palavras da Haylen, que o app não conseguiu abrir a saída de áudio, que ele roda sem som até o sistema permitir e o que a pessoa pode conferir, com o motivo como um valor tipado que os testes conferem.

#### Acceptance criteria

- [x] O aviso do áudio não tem nenhum texto da biblioteca de áudio, e os testes `EngineMessagesTest` cobrem esse caso.
- [x] O motivo da falha é um valor tipado com teste.

#### Attachments

- None

### KB-319

- **Title:** Juntar famílias de métodos que descrevem um só estado num método com um enum
- **Status:** todo
- **Type:** refactor
- **Priority:** medium
- **Complexity:** 6

#### Description

O modo do mouse do [KB-293](#kb-293) juntou várias chamadas que descreviam um só estado, como esconder o cursor e travar o mouse, num modo com um enum, e assim acabaram as combinações contraditórias. O dono pediu o mesmo em toda a engine, só onde fizer sentido. A revisão passa por toda a API pública de C++ e de Lua e acha as famílias de métodos ou de booleanos que descrevem estados que se excluem, como um par de `setX` e `setY` que não podem valer ao mesmo tempo ou vários booleanos que formam um modo. Cada uma vira uma propriedade com um enum de nomes comuns, como as engines grandes fazem, com a tabela de nomes do enum, a binding Lua, os testes e a documentação, e nada dos nomes de antes fica no repositório. Uma família só muda quando os estados de fato se excluem: opções independentes continuam separadas. A regra entra em `docs/tools/api-policy.md`.

#### Acceptance criteria

- [ ] Toda família candidata da API pública está listada com o seu veredito: vira um enum ou continua como está, com o motivo.
- [ ] Cada família que muda vira uma propriedade com um enum, em C++ e em Lua, com testes e documentação, e a busca pelos nomes de antes está vazia.
- [ ] O `docs/tools/api-policy.md` diz quando um estado é um enum e quando são opções independentes.

#### Attachments

- None

### KB-320

- **Title:** Conferir no Wayland duas telas iguais pelo nome da saída
- **Status:** done
- **Type:** test
- **Priority:** medium
- **Complexity:** 2
- **Finished:** 2026-11-26
- **Progress:** No `main` (`9579a1f3e`). O Sway sem tela, com duas saídas de 1920×1080, a segunda na escala 2 e sem X11, mostrou: A execução completa 45768153154 no `main` (`e93adbd43`) passou em todos os jobs.
  - os ids `HEADLESS-1` e `HEADLESS-2`;
  - a saída na tela que o id nomeia;
  - a tela cheia e a tela cheia exclusiva caindo na tela escolhida, com o Vulkan e com o OpenGL.

Dois defeitos foram corrigidos:
  - A escala vem da densidade de pixels do modo da área de trabalho, pelo `WaylandDisplays::readScale`.
  - O `outputShown` sai só quando a janela da saída chegou ao seu lugar, pela classe nova `OutputPlacement`, no código comum de saídas do macOS, do Windows e do Linux. Uma saída que ainda não chegou desenha a sua cor de fundo e fica `opening`.

Os testes `OutputPlacementTests` e `DisplayLuaTest.AnnouncesAnOutputOnceItsWindowReachedItsPlace` cobrem as correções. Falta a execução completa da CI.

#### Description

O [KB-009](#kb-009) passa a nomear as telas do Wayland pelo nome da saída, como `DP-1`, por um patch do SDL, e lista os modos em pixels. Falta conferir numa máquina Linux com duas telas iguais no Wayland, sem X11: a lista de telas mostra as duas com ids iguais aos nomes das saídas e o modelo como nome, uma saída e a tela cheia caem na tela que o id nomeia, e a tela cheia exclusiva acha um modo da lista, com os modos em pixels na escala 2. Roda na mesma sessão de nuvem do [KB-316](#kb-316), que também precisa do Wayland.

#### Acceptance criteria

- [x] As três conferências passam numa máquina Linux com duas telas iguais no Wayland, com a evidência no cartão.

#### Attachments

- None

### KB-321

- **Title:** Corrigir os defeitos confirmados da revisão da RHI no SDL
- **Status:** done
- **Type:** fix
- **Priority:** high
- **Complexity:** 6
- **Finished:** 2026-11-26
- **Progress:** Commit `91f42770b`, junto com o KB-327. Os testes de regressão do S12 e do S13 estão no commit `ab109686c`. No `main` desde `a6c026e89`. A execução completa 45769060354 do branch passou em todos os jobs, com 72 testes do Direct3D 11 no WARP, que tem a fence do Direct3D 11.4. As verificações da árvore enviada também passaram: os testes da engine, do Vulkan e do OpenGL no Linux com o GCC, os de GPU da web no WebGL2 e no WebGPU, os 3061 testes da engine no Mac, os 86 do Metal e o pytest. Falta a execução completa do bloco no `main`.

A execução completa 45824669078 no `main` (`fefb03df5`) passou em toda plataforma da camada SDL: macOS, Windows, Linux, as plataformas da Apple e a web.
- **Parent:** [KB-006 · Fechamento da plataforma em SDL3 e da RHI](#kb-006)

#### Description

A revisão do [KB-009](#kb-009) confirmou estes defeitos no SDL, que ainda não foram corrigidos: S2 (o foco que sai por uma janela de saída nunca é avisado); S5 (a caneta manda eventos de mouse e de toque juntos, pela dica de caneta como mouse que fica ligada); S6 (uma partida na web em que nenhuma API gráfica funciona só registra no log e não chega à página); S7 (as janelas de saída traduzem o ponteiro diferente da janela principal: sinal da roda horizontal, botões extras e modificadores); S10 (os resultados das chamadas de contexto do GL são ignorados); S11 (o `SDL_Metal_CreateView` não é conferido); S12 (a falha ao empurrar um marcador não é tratada); S13 (uma saída antecipada pula a limpeza); e conferir os incertos S8 (soltar teclas perdido com um campo de texto em foco) e S9 (o filtro do voltar do tvOS). Cada um é corrigido na raiz com um teste que falha sem a correção, e um incerto é confirmado ou descartado com o motivo. Os que só aparecem em hardware, como os do Direct3D, rodam na CI completa ou numa máquina da nuvem. Vêm antes da fase 1 do 3D, que estende a RHI.

#### Acceptance criteria

- [x] Cada defeito da lista está corrigido com o seu teste, e cada incerto tem o seu veredito.
- [x] A CI completa passa nas APIs que o cartão toca.

#### Attachments

- None

### KB-322

- **Title:** Corrigir os defeitos confirmados da revisão da RHI no Direct3D
- **Status:** done
- **Type:** fix
- **Priority:** high
- **Complexity:** 6
- **Finished:** 2026-11-26
- **Progress:** Commit `0c053245c`. No `main` desde `a6c026e89`. A execução completa 45769060354 do branch passou em todos os jobs, com 72 testes do Direct3D 11 no WARP, que tem a fence do Direct3D 11.4. As verificações da árvore enviada também passaram: os testes da engine, do Vulkan e do OpenGL no Linux com o GCC, os de GPU da web no WebGL2 e no WebGPU, os 3061 testes da engine no Mac, os 86 do Metal e o pytest. Falta a execução completa do bloco no `main`.
  - D5: as superfícies acrescentadas seguem as amostras da janela.
  - D6: o `addSurface` devolve as suas vistas quando falha.
  - D7: falhas de apresentação que não são perda de dispositivo lançam erro.
  - D8: o offset do `writeBuffer`, a regra dos slots e os registradores repetidos.
  - D9: os destroys nunca alocam.
  - D11: o tempo de GPU do D3D12 inclui a lista de transferência.
  - D13: o `Adapter::list` confere a falha.
  - D14: confirmado; cada pass define as suas tabelas de novo.

O D10 foi descartado: o `Trim` só precisa do `ClearState` para soltar as ligações, e os buffers da swapchain já estão soltos antes do `ResizeBuffers`. Decisão do dono para o D12: o Direct3D 11 exige a fence do Direct3D 11.4 e bloqueia no evento dela, num caminho só. Uma GPU cujo driver não tem essa fence abre na próxima API da ordem do app.

A execução completa 45788247987 no `main` (`a96a52a3a`) passou nos testes do Windows, com os testes de GPU do Direct3D 11 e 12.
- **Parent:** [KB-006 · Fechamento da plataforma em SDL3 e da RHI](#kb-006)

#### Description

A revisão do [KB-009](#kb-009) confirmou estes defeitos no Direct3D, que ainda não foram corrigidos: D2 (a imagem de resolve de um pass pode ser lida dentro do mesmo pass, o que pede uma regra do contrato no dispositivo nulo); D4 (falta a capacidade do tamanho de volume); D5 (as contagens de amostras das superfícies acrescentadas podem divergir); D6 (o `addSurface` vaza descritores quando falha); D7 (falhas de apresentação que não são perda de dispositivo somem); D8 (lacunas de validação: o offset do `writeBuffer`, a regra errada do `readRegisters` e slots de textura repetidos); D9 (funções `noexcept` que alocam); D11 (o tempo de GPU deixa de fora a lista de transferência); D12 (o D3D11 espera o quadro girando a CPU); D13 (o `Adapter::list` pode chamar um adaptador nulo); e conferir os incertos D10 e D14. Cada um é corrigido na raiz com um teste que falha sem a correção, e um incerto é confirmado ou descartado com o motivo. Os que só aparecem em hardware, como os do Direct3D, rodam na CI completa ou numa máquina da nuvem. Vêm antes da fase 1 do 3D, que estende a RHI.

#### Acceptance criteria

- [x] Cada defeito da lista está corrigido com o seu teste, e cada incerto tem o seu veredito.
- [x] A CI completa passa nas APIs que o cartão toca.

#### Attachments

- None

### KB-323

- **Title:** Corrigir os defeitos confirmados da revisão da RHI no OpenGL e WebGPU
- **Status:** done
- **Type:** fix
- **Priority:** high
- **Complexity:** 6
- **Finished:** 2026-11-26
- **Progress:** Commits `0c053245c` e `a6c026e89`. O G7 faz o OpenGL desenhar a profundidade de 0 a 1 com o `glClipControl`, informa a faixa de profundidade ao Lua e repina o compilador de shaders em `79cf887`, com os 61 pacotes de teste compilados de novo. No `main` desde `a6c026e89`. A execução completa 45769060354 do branch passou em todos os jobs, com 72 testes do Direct3D 11 no WARP, que tem a fence do Direct3D 11.4. As verificações da árvore enviada também passaram: os testes da engine, do Vulkan e do OpenGL no Linux com o GCC, os de GPU da web no WebGL2 e no WebGPU, os 3061 testes da engine no Mac, os 86 do Metal e o pytest. Falta a execução completa do bloco no `main`.
  1. O compilador para de converter. O commit dele é refeito, com uma release nova e um pin novo.
  2. O `gpu::Device` ganha a faixa de profundidade: 0 a 1 no Metal, Direct3D, Vulkan e WebGPU, e no OpenGL onde existe `glClipControl`, que o dispositivo liga. Onde não existe, a faixa é -1 a 1.
  3. O Lua lê `graphics.depthRange()`, e as projeções de `haylen.math` usam essa faixa.

O G3 troca o máximo de amostras pelas contagens de amostras de cada formato, lidas em todo dispositivo. O D4 acrescenta `maxVolumeSize` e `maxCubeSize`. Os dois chegam ao Lua.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-006 · Fechamento da plataforma em SDL3 e da RHI](#kb-006)

#### Description

A revisão do [KB-009](#kb-009) confirmou estes defeitos no OpenGL e WebGPU, que ainda não foram corrigidos: G3 (o WebGPU anuncia 4 amostras para formatos que não aceitam multiamostragem, o que pede uma capacidade de amostras por formato); G4 (o WebGPU pula chamadas em silêncio sem pass aberto e lança `std::runtime_error` em vez de `ContractError` numa quebra de contrato); G5 (uma mudança de tamanho no meio do quadro no WebGPU muda o tamanho do pass cedo demais); G6 (o `attachSurface` do GL guarda um tamanho pendente velho); G7 (falta o `glClipControl` e a capacidade da faixa de profundidade que o `AGENTS.md` promete); e conferir os incertos G8, G9 e G10. Cada um é corrigido na raiz com um teste que falha sem a correção, e um incerto é confirmado ou descartado com o motivo. Os que só aparecem em hardware, como os do Direct3D, rodam na CI completa ou numa máquina da nuvem. Vêm antes da fase 1 do 3D, que estende a RHI.

#### Acceptance criteria

- [x] Cada defeito da lista está corrigido com o seu teste, e cada incerto tem o seu veredito.
- [x] A CI completa passa nas APIs que o cartão toca.

#### Attachments

- None

### KB-324

- **Title:** Corrigir os defeitos confirmados da revisão da RHI no Vulkan
- **Status:** done
- **Type:** fix
- **Priority:** high
- **Complexity:** 6
- **Finished:** 2026-11-26
- **Progress:** Commit `0c053245c`. O ponto de injeção de falha do V1 e o seu teste estão no commit `ab109686c`. Os testes de superfície do Linux rodam sob `xvfb-run`. No `main` desde `a6c026e89`. A execução completa 45769060354 do branch passou em todos os jobs, com 72 testes do Direct3D 11 no WARP, que tem a fence do Direct3D 11.4. As verificações da árvore enviada também passaram: os testes da engine, do Vulkan e do OpenGL no Linux com o GCC, os de GPU da web no WebGL2 e no WebGPU, os 3061 testes da engine no Mac, os 86 do Metal e o pytest. Falta a execução completa do bloco no `main`.

A execução completa 45888323959 no `main` (`bd32658b6`) passou nos testes do Linux, do macOS e do Windows, nos sanitizers de endereços e de threads, nos fuzzers, nos SDKs e apps de toda plataforma, no projeto de testes e nos testes de UI do Mac e do Android; o job de GPU do Android falhou só num teste do KB-051, e o de UI da Apple só pelo simulador que parou (KB-349).
- **Parent:** [KB-006 · Fechamento da plataforma em SDL3 e da RHI](#kb-006)

#### Description

A revisão do [KB-009](#kb-009) confirmou estes defeitos no Vulkan, que ainda não foram corrigidos: V1 (um dispositivo perdido deixa o quadro e as swapchains abertos, e um `detachSurface` ou `removeSurface` depois pode terminar o app, o que pede um ponto de injeção de falha nos testes); V2 (uma aquisição que falha é tentada de novo por cada pass de swapchain do quadro); V4 (os limites da GPU lançam `ContractError`, e um cubo de lados diferentes não é recusado); V5 (os formatos de render anunciados são conferidos com menos usos do que o `makeImage` pede); V6 (slots sem conferência para quem chama direto); V7 (grupos de depuração fora de um pass encerram o render da swapchain); V8 (o `addSurface` é mais rígido que o dispositivo nulo); V9 (a preparação dos módulos de shader segura a trava enquanto compila); e conferir os incertos V3 e V10. Cada um é corrigido na raiz com um teste que falha sem a correção, e um incerto é confirmado ou descartado com o motivo. Os que só aparecem em hardware, como os do Direct3D, rodam na CI completa ou numa máquina da nuvem. Vêm antes da fase 1 do 3D, que estende a RHI.

#### Acceptance criteria

- [x] Cada defeito da lista está corrigido com o seu teste, e cada incerto tem o seu veredito.
- [x] A CI completa passa nas APIs que o cartão toca.

#### Attachments

- None

### KB-325

- **Title:** O teste dos bytes que esperam para sair do WebSocket falha às vezes no macOS
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-25
- **Progress:** Corrigido em `38fbaa844`: o socket guarda a sua própria contagem dos bytes que esperam, que sobe em cada envio e só cai no começo de um quadro, como nos navegadores. O teste novo passou 500 vezes seguidas neste Mac e falha 5 de 5 sem a correção. Os testes do macOS passaram em três execuções completas seguidas: a do branch da RHI, a 45699086982 e a 45711109150.

#### Description

Na execução completa 45585549922, o teste `WebSocketTest.CountsTheBytesThatWaitToBeWritten` falhou no macOS: o `getBufferedAmount()` deu 0 logo depois de oito envios de 1 MiB, e o mesmo teste passa nas execuções de push do `main`. É uma condição de corrida no próprio `main`. A causa é achada na raiz, no teste ou no código, sem afrouxar o teste e sem esperar um tempo fixo.

#### Acceptance criteria

- [x] A causa da diferença está achada e corrigida com um teste que falha sem a correção.
- [x] O teste passa em execuções completas seguidas no macOS.

#### Attachments

- None

### KB-326

- **Title:** Um app que redesenha só quando algo muda continua enviando pelo WebSocket enquanto há bytes à espera
- **Status:** done
- **Type:** bug
- **Priority:** medium
- **Complexity:** 2
- **Finished:** 2026-11-26
- **Progress:** No `main` (`ad2bc381d`). A execução completa 45739096140 no `main` (`29e7221ca`) passou nos testes da engine de Linux, macOS e Windows, com o `NetRedrawTest.FinishesAnUploadWithoutAnotherChange`.

#### Description

Num app com `window.redraw` igual a `onChange`, os sockets só andam nos quadros que atualizam, e a contagem de bytes à espera que cai não pede um quadro. Assim, um envio que espera o `bufferedAmount` baixar pode parar depois dos quadros de acomodação. O plugin da rede passa a responder `isAnimating` enquanto algum socket tem bytes à espera, para que o app continue tendo quadros até a contagem chegar a zero, sem pedir quadros quando não há nada à espera.

#### Acceptance criteria

- [x] Num app `onChange`, um envio grande pelo WebSocket termina sem nenhuma outra mudança no app, provado por um teste da engine.
- [x] Sem bytes à espera, o plugin da rede não pede quadros.

#### Attachments

- None

### KB-327

- **Title:** As mensagens da camada SDL não repetem o texto de erro do SDL
- **Status:** done
- **Type:** bug
- **Priority:** medium
- **Complexity:** 3
- **Finished:** 2026-11-26
- **Progress:** Commit `91f42770b`. Uma mensagem nova do Wayland, que veio do KB-320, também passou a usar palavras da Haylen. No `main` desde `a6c026e89`. A execução completa 45769060354 do branch passou em todos os jobs, com 72 testes do Direct3D 11 no WARP, que tem a fence do Direct3D 11.4. As verificações da árvore enviada também passaram: os testes da engine, do Vulkan e do OpenGL no Linux com o GCC, os de GPU da web no WebGL2 e no WebGPU, os 3061 testes da engine no Mac, os 86 do Metal e o pytest. Falta a execução completa do bloco no `main`.

A execução completa 45788247987 no `main` (`a96a52a3a`) passou no format, nos testes da tooling com o `EngineMessagesTest` e nos testes de toda plataforma que compilou.
- **Parent:** [KB-006 · Fechamento da plataforma em SDL3 e da RHI](#kb-006)

#### Description

O trabalho da plataforma achou cerca de 18 mensagens em `engine/src/platform/sdl/` que acrescentam o texto de `SDL_GetError()`. A regra das mensagens do `AGENTS.md` diz que nenhuma mensagem da engine tem palavras de uma biblioteca que ela usa. Cada mensagem passa a dizer, com palavras da Haylen, o que aconteceu, com o quê e o que fazer, com o motivo como um valor tipado onde um teste o confere, e o `EngineMessagesTest` passa a falhar numa mensagem da engine que leva o texto de `SDL_GetError()`. Quando o texto do SDL ajuda a investigar, ele vai só para o log de diagnóstico que a própria regra permite, se ela permitir, e senão sai.

#### Acceptance criteria

- [x] Nenhuma mensagem da engine leva o texto de `SDL_GetError()`, e o `EngineMessagesTest` falha se uma voltar.
- [x] Cada mensagem diz o que aconteceu e o que fazer, com palavras da Haylen.

#### Attachments

- None

### KB-328

- **Title:** Ritmo de quadros de baixa latência em todo dispositivo de GPU
- **Status:** testing
- **Type:** feature
- **Priority:** high
- **Complexity:** 7
- **Progress:** No `main` (`05d242ea3` a `f71c9a58a`), em três commits: a espera pela tela entre os quadros em todo dispositivo de GPU (contrato de ports 17), a idade da entrada em `debug.stats().frame.inputAge`, e o ritmo da Apple com o `CAMetalDisplayLink` e o `HaylenFramePacer`.

Os lotes acharam e corrigiram cinco defeitos: um inicializador sem `inputAge` no `Stats.cpp`, a plataforma de teste que recusava links, o handler de apresentação que os SDKs dos simuladores não têm, a espera que recusava o quadro aberto por uma leitura ou um upload (no Direct3D e no Android) e o app coberto que congelava no iOS. O congelamento do app coberto é provado pelos testes de UI PLG-008, PLG-009 e StoreTests no simulador do iOS: os três falhavam sem a correção. Nenhum teste headless consegue mostrá-lo, porque o `CAMetalDisplayLink` só entrega atualizações a uma camada que está numa tela.

Passaram o Mac (3278 testes, Metal, GPU e UI do simulador do iOS), o Linux com GCC e clang, Vulkan, OpenGL, WebGL2 e WebGPU, o emulador Android (218 testes de GPU) e o Windows com o MSVC (3277 testes, e 120 testes de GPU no Direct3D 11 e 12 na placa e no WARP). A execução completa 45818469640 passou nos testes do Windows e nos jobs de UI da Apple. A próxima execução completa do `main` dá a prova final.
- **Parent:** [KB-006 · Fechamento da plataforma em SDL3 e da RHI](#kb-006)

#### Description

A revisão do D12 achou que o Metal e o Vulkan esperam o quadro depois de entregar os eventos do quadro e pegam a imagem da swapchain no meio do quadro, por isso a entrada que aparece na tela pode ter de 2 a 3 quadros de idade. No Metal, isso vem dos 3 quadros em voo e do `nextDrawable` com 3 drawables. No Vulkan, vem da espera da fence depois da entrada, da aquisição no meio do quadro e do FIFO com uma imagem a mais que o mínimo. O Direct3D 11 e o 12 já esperam o objeto de latência da swapchain antes de o quadro seguinte ler a entrada. A Haylen ganha um método do contrato, como `gpu::Device::waitForDisplay()`, que toda camada de plataforma chama antes de ler os eventos de um quadro: a linha de quadros do Android, a camada do worker e o SDL no fim de cada iteração. Os dispositivos o implementam assim:
  - Metal: o `CAMetalDisplayLink` onde o sistema o tem e menos drawables.
  - Vulkan: a espera antes da entrada, com `VK_KHR_present_id` e `VK_KHR_present_wait` onde o driver os tem.
  - OpenGL, WebGPU e o dispositivo nulo: o equivalente real de cada um.

Assim, a entrada chega à tela com a menor idade que a tela permite, sem custo no quadro e sem perder quadros.

#### Acceptance criteria

- [ ] Toda camada de plataforma espera a tela antes de ler os eventos, e todo dispositivo implementa a espera de verdade.
- [ ] Um teste mede a idade da entrada na tela em cada API que a CI roda, e a documentação da RHI descreve o ritmo.

#### Attachments

- None

### KB-329

- **Title:** No Mac Catalyst e no iPad, cliques e teclas vêm do UIKit, de qualquer origem
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-11-26
- **Progress:** No `main` (`19dc9dd07` e `fb1df32f8`). A execução completa 45739096140 no `main` (`29e7221ca`) passou no job `Mac UI tests` inteiro, com os 6 testes do Mac Catalyst, o Tab incluído, e os passos do Tiny Island, e nos testes de UI do simulador do iOS com o `KeyboardTests`. O `KeyboardTests` também passou num simulador vazio do iPad Pro 13 polegadas. Falta a execução completa da CI do bloco. A execução completa 45768153154 também passou em todos os jobs com o Tab corrigido.
  - `sdl-uikit-presses.patch`: toda tecla vem dos `presses` do UIKit, e a view do SDL vira o primeiro respondedor fora do tvOS.
  - `sdl-uikit-pointer.patch`: com o ponteiro solto, os botões vêm dos toques de ponteiro do UIKit, e a roda vem do gesto novo `HaylenScrollGesture`, com as fases e os pontos precisos. Com o ponteiro travado, o mouse do GameController informa botões, roda e movimento, porque o UIKit não informa um ponteiro travado. No tvOS, o GameController continua informando o mouse.

O leitor do teclado do GameController do runtime saiu. O teste novo `KeyboardTests` (INP-001) roda no macOS, no Catalyst e no simulador do iOS. Os patches compilam sem avisos para o simulador do iOS, o Catalyst, o simulador do tvOS e o do visionOS. A execução completa 45711109150 é a primeira prova num app. Falta também o teste de teclas no simulador do iPad.

A execução completa 45788247987 no `main` (`a96a52a3a`) passou nos testes de UI do Mac Catalyst e do iOS.
- **Parent:** [KB-006 · Fechamento da plataforma em SDL3 e da RHI](#kb-006)

#### Description

No Mac Catalyst, e no iPad com um ponteiro, o SDL ignora os cliques que o UIKit entrega sempre que existe um mouse do GameController, e lê os botões só desse mouse, que vê só o hardware de verdade. Por isso um app da Haylen no Catalyst não recebe nenhum clique gerado por software: os testes de UI, o Controle por Voz, o Controle Assistivo, as Teclas do Mouse e o compartilhamento de tela. As teclas do jogo vêm do teclado do GameController do mesmo jeito.

Um patch pequeno do SDL passa a tirar os botões e a roda dos eventos de ponteiro do UIKit, e as teclas dos `pressesBegan` e `pressesEnded`, que trazem qualquer origem. O mouse do GameController fica só para o movimento cru do ponteiro travado, onde o UIKit não dá deltas, e o teclado do GameController fica só onde o UIKit comprovadamente não basta.

#### Acceptance criteria

- [x] Os 5 testes de texto passam no Mac Catalyst, e um teste de teclas passa no Catalyst e no simulador do iPad.
- [x] Os modos `locked`, `confined` e `confinedHidden` do mouse continuam funcionando pelo UIKit e pela resposta do sistema.
- [x] O patch está documentado em `docs/tools/build.md`, e `docs/tools/distribution.md` descreve o comportamento.

#### Attachments

- None

### KB-330

- **Title:** No Android, o teclado fecha às vezes quando o aparelho gira com um campo editando
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 4
- **Finished:** 2026-11-26
- **Progress:** A causa está achada, e a engine não tinha defeito: o teclado nunca fecha quando o aparelho gira. Durante a animação do giro, o teclado refaz a sua view, e por um instante todas as leituras de acessibilidade mentem: No `main` em `a9b958059`. No emulador passaram os 5 testes de texto em 5 rodadas, o teste do giro 10 de 10 e os testes de notificação, e os 3037 testes da engine passam. A execução completa 45768153154 no `main` (`e93adbd43`) passou em todos os jobs.
  - a raiz do teclado vem vazia;
  - a busca do teste falha;
  - a janela do teclado some da lista de janelas por até meio segundo.

Em 24 rodadas no emulador, 133 amostras feitas durante os giros mostraram o registro do próprio serviço de teclado sempre com `mInputShown=true`. O teste passa a ler esse registro em `dumpsys input_method`, sem repetir e sem esperar mais. O campo existe em toda versão do Android desde a API 27, conferido no código do AOSP de cada versão. Uma versão sem o campo faz o teste falhar com uma frase que diz a versão. Falta rodar a verificação final no emulador e as verificações.
- **Parent:** [KB-010 · Estabilização do texto, da ferramenta, dos samples e revisão geral](#kb-010)

#### Description

A execução completa 45711109150 falhou no teste de UI do Android `TextInputTests.theFieldKeepsItsTextAndItsFocusWhenTheDeviceTurns` com a frase "The keyboard closes when the device turns." (`TextInputTests.kt:138`). O manifesto gerado do projeto de testes é igual ao de antes. Um teste que passa e falha no mesmo código é um defeito: a causa é achada e corrigida na raiz, sem afrouxar o teste nem esperar mais tempo.

#### Acceptance criteria

- [x] A causa está achada e corrigida na raiz, com um teste que falha sem a correção.
- [x] O teste de UI passa em execuções seguidas do emulador.

#### Attachments

- None

### KB-331

- **Title:** A verificação de cada commit pega os avisos que só o GCC e o MSVC dão
- **Status:** done
- **Type:** improvement
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-26
- **Progress:** No `main` (`2b194f9d2` a `39aa809e3`), em cinco commits:
  - as opções dos cabeçalhos do Windows passam pelo CMake;
  - o código do Windows não dá mais avisos com o GCC;
  - o clang ganha `-Wshadow-field-in-constructor`;
  - o benchmark de conteúdo usa a ABI certa do Lua;
  - o `haylen test` compila todos os alvos, e `--compiler gcc` roda a verificação com o GCC só em hosts Linux.

O gate do Mac passou com 3157 testes, e o gate da nuvem, feito com `git archive` em pastas novas, passou com clang e GCC, 3152 testes cada, mais a verificação do GCC, o pytest e o format. O código do Windows é conferido numa máquina Windows, e a próxima execução completa dá a prova do MSVC.

A execução completa 45824669078 no `main` (`fefb03df5`) passou nos testes do Windows com o MSVC, que compilaram todos os alvos com avisos como erros, e nos testes do Linux e do macOS. O Android, que os gates do cartão não compilaram, mostrou um aviso novo do clang em `AndroidEglContext.cpp`, que outra linha corrige.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

No mesmo dia, três commits passaram na verificação do Mac e quebraram a CI completa por avisos que o clang não dá. Dois foram o `-Wshadow` do GCC, com um local de um teste de GPU que esconde um membro da fixture, e um foi o C4189 do MSVC, com um local sem uso no Direct3D 11. Cada rodada da CI do Windows leva horas. A regra de nomes do `AGENTS.md` já proíbe um local com o nome de um membro da sua classe. O esperado é que a verificação de cada commit pegue esses casos antes da CI, pela forma mais comum e rápida que se mostrar certa: um teste do repositório para a regra dos nomes, a compilação dos arquivos mudados com o GCC num contêiner, ou as duas.

#### Acceptance criteria

- [x] Um local que esconde um membro e um local sem uso falham na verificação de cada commit, no Mac, antes da CI.
- [x] A verificação continua rápida, e a documentação dos testes a descreve.

#### Attachments

- None

### KB-332

- **Title:** O teste de UI do tvOS espera o teclado do sistema aceitar teclas antes de digitar
- **Status:** done
- **Type:** bug
- **Priority:** medium
- **Complexity:** 3
- **Finished:** 2026-11-26
- **Progress:** No `main` em `c45fed69e`. O teste espera a linha de texto do teclado do sistema ter o foco, digita nela e confere que ela mostra o texto, sem atraso fixo. Ele passou 6 de 6 vezes num simulador vazio do Apple TV 4K. Numa rodada do código antigo apareceu outra falha, um tempo esgotado do XCUITest na abertura: a linha de quadros do app ficou parada cerca de 90 segundos depois de abrir. O trabalho do Mac investiga a causa com 20 rodadas que guardam o resultado de qualquer falha. Falta a execução completa da CI.

A execução completa 45788247987 no `main` (`a96a52a3a`) passou nos testes de UI do tvOS.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

Na execução 45713517687, o `RemoteTextInputTests.testTheKeyboardOfTheSystemTypesIntoTheSearch` falhou no simulador do Apple TV 4K (4ª geração) com tvOS 27.2. A captura feita 1 s depois do `typeText` mostra o teclado do sistema com a linha de texto vazia, e a captura final mostra a busca vazia, então as teclas que o XCUITest digitou nunca chegaram ao teclado do sistema. O teste digita assim que `app.keyboards.firstMatch` existe, o que é cedo demais para o simulador mais lento da CI. Nenhum código do app roda dentro desse teclado. A correção é sincronizar o teste com o estado real do teclado do sistema, esperando o campo do teclado ter o foco ou o texto digitado aparecer nele, nunca com um atraso fixo.

#### Acceptance criteria

- [x] O teste espera um sinal real do teclado do sistema antes de digitar e confere o texto no teclado antes de seguir.
- [x] O teste passa em rodadas seguidas no simulador do tvOS e na CI.

#### Attachments

- None

### KB-333

- **Title:** No Android, o campo levantado não cai e sobe de novo quando o aparelho gira com o teclado aberto
- **Status:** done
- **Type:** bug
- **Priority:** medium
- **Complexity:** 4
- **Finished:** 2026-11-26
- **Progress:** Sem mudança na engine, por decisão: ela segue as insets do teclado como o Android as entrega, como os apps nativos. As gravações do emulador mostram o campo levantado em todo quadro do giro. Uma sonda temporária mostrou o Android escondendo o teclado e mostrando de novo com a sua animação normal, dentro da tela congelada e da animação do giro. O `docs/ui/text-input.md` descreve isso em `b3c15ed89`. As verificações passaram: 3058 testes da engine, o formato e o pytest.

Decisão: a engine segue as insets do teclado exatamente como o Android as entrega, como fazem os apps nativos com `adjustResize` ou `imePadding`. Segurar a altura antiga seria adivinhar, e amortecer a subida esconderia o sintoma. Falta registrar esse comportamento na documentação do teclado do Android.
- **Parent:** [KB-010 · Estabilização do texto, da ferramenta, dos samples e revisão geral](#kb-010)

#### Description

O trabalho do [KB-330](#kb-330) viu que, durante o giro do aparelho, o app informa à engine um teclado de altura 0 por cerca de 250 a 750 ms, porque as insets do teclado do sistema vão a nulo enquanto o teclado refaz a sua view, e voltam depois. Assim, o campo que a engine levanta acima do teclado pode cair e subir de novo dentro da animação do giro. Os apps nativos seguem a animação das insets do teclado, e o conteúdo acompanha o teclado sem saltos. O primeiro passo é ver nas capturas do emulador se o salto aparece. Se aparecer, a engine segue o estado do teclado pela animação das insets do Android, sem tratar a falta momentânea como um teclado fechado, e um teste de UI prova que o campo não salta no giro.

#### Acceptance criteria

- [x] As capturas do giro com o teclado aberto mostram se o campo salta, e um salto que apareça está corrigido na raiz.
- [x] Um teste confere que a altura do teclado que a engine recebe não cai a 0 num giro em que o teclado continua aberto.

#### Attachments

- None

### KB-334

- **Title:** O `haylen app verify` de um produto da Apple acha o projeto do último build
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 2
- **Finished:** 2026-11-26
- **Progress:** No `main` em `dbcbc8dac`. A causa: a preparação grava `haylen-preparation.json` em `project/` da pasta do produto, mas o `ProductRecord.load` procurava o arquivo no projeto que a ferramenta nativa abre, que na Apple é `build/App.xcodeproj`. A regra agora fica num lugar só, `PreparationState`, que sempre usa `project/` da pasta do produto. O teste `AppleBuildTest.test_the_last_build_loads_with_the_xcode_project_of_the_build_folder_and_passes_the_verification` falha sem a correção. As verificações passaram: o formato e 590 testes do pytest. Falta rodar o `haylen app verify` de ponta a ponta num build da Apple, com um SDK da revisão atual, na próxima execução completa.

A execução completa 45788247987 no `main` (`a96a52a3a`) passou nos jobs dos apps da Apple e nos testes da tooling.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

O `haylen app verify` de um produto da Apple falha com a frase de que o projeto `…/build/App.xcodeproj` do último build sumiu. O registro do produto guarda o xcodeproj em `project`, enquanto o `PreparationState.read` procura em `project/`, então os dois lados não concordam sobre onde fica o projeto gerado. A correção faz os dois lerem o mesmo lugar, de uma regra só, com um teste que falha sem ela.

#### Acceptance criteria

- [x] O `haylen app verify` de um produto da Apple passa depois de um build, e um teste do pytest prova isso.

#### Attachments

- None

### KB-335

- **Title:** O teste do corpo grande pelo TLS do Varn falha às vezes no Windows arm64
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 4
- **Finished:** 2026-11-26
- **Progress:** No Varn `main` e na release `v0.0.1` (`7e94e40`), e no Haylen `main` (`339a7f5ea`), que fixa o Varn nesse commit. A causa estava no servidor: o fim da resposta fechava a conexão TLS logo depois de enviá-la, e o desligamento não bloqueante do Poco tentava o aviso de fim de sessão uma vez só. No Windows o buffer do socket costuma estar cheio nessa hora, então o aviso ficava preso e o cliente via a conexão acabar antes do fim da sessão. Um patch pequeno do Poco manda o aviso na tentativa seguinte, e o servidor espera o socket ter espaço antes de fechar. O teste `TlsServerSocket.ASessionEndThatDidNotFitLeavesOnTheNextShutdown` reproduz o caso sempre do mesmo jeito e falha sem o patch. As execuções do Varn passaram em todos os sistemas, Windows x86_64 e arm64 inclusive, e o Haylen passou no gate do Mac e no Linux com GCC e clang. A próxima execução completa do Haylen dá a prova final.

A execução completa 45824669078 no `main` (`fefb03df5`), que fixa o Varn `7e94e40`, passou nos testes do Linux, do macOS e do Windows.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

No ramo temporário do Varn, a execução 45780994354 do Windows arm64 falhou no `SocketTls.ALargeBodyArrivesWhole`. O `receive` do cliente falhou com "the connection ended before the TLS session was closed" enquanto lia um corpo de 3 MiB pelo TLS. O mesmo job passou no `main` do Varn, e a mudança do KB-331 não toca esse caminho, então é uma corrida antiga do stream de TLS do Varn ou do servidor do teste no Windows. Um teste que às vezes falha é um defeito: a causa é achada e corrigida na raiz, sem repetir o teste até passar, e a correção entra no mesmo commit único do Varn.

#### Acceptance criteria

- [x] A causa está achada e corrigida na raiz, com um teste que falha sem a correção.
- [x] O teste passa em rodadas seguidas no Windows arm64 e nos outros sistemas da CI do Varn.

#### Attachments

- None

### KB-336

- **Title:** As árvores 3D móveis consultam tão rápido quanto o BVH estático
- **Status:** todo
- **Type:** improvement
- **Priority:** medium
- **Complexity:** 4
- **Progress:** Ainda não começou.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

O benchmark do [KB-190](#kb-190) mostra que as consultas por caixa, raio e vizinho mais próximo do `AabbTree3D` e da `Octree` são cerca de 10 vezes mais lentas que as do `Bvh`, porque as árvores montadas uma entrada por vez ficam de pior qualidade. As árvores dinâmicas das engines grandes mantêm a qualidade com inserção pelo custo de área e rotações, e refazem as partes que se degradam. O esperado é que as árvores móveis fiquem perto do BVH nas consultas, medido no benchmark e registrado no guia.

#### Acceptance criteria

- [ ] As consultas do `AabbTree3D` e da `Octree` ficam perto das do `Bvh` no benchmark, com os números no guia.

#### Attachments

- None

### KB-337

- **Title:** O `haylen engine bench` roda os benchmarks num celular de verdade
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5
- **Progress:** Ainda não começou.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

O `haylen engine bench` roda só na máquina do host, então nenhum benchmark mede um celular modesto. O `AGENTS.md`, porém, pede medidas num aparelho modesto, como uma GPU Adreno 610. O comando passa a rodar os benchmarks no emulador e num aparelho do Android e no simulador e num aparelho da Apple, e também no AWS Device Farm, com os mesmos números P50, P95 e P99 e o mesmo relatório.

#### Acceptance criteria

- [ ] O `haylen engine bench --target android` e o `--target ios` rodam num aparelho e no Device Farm e mostram o relatório.

#### Attachments

- None

### KB-338

- **Title:** O hash FNV-1a fica num lugar só da engine
- **Status:** todo
- **Type:** refactor
- **Priority:** medium
- **Complexity:** 2
- **Progress:** Ainda não começou.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

O hash FNV-1a está escrito em três lugares: na física 2D, no cache de bind groups do WebGPU e no `StateHasher` da física 3D. O `AGENTS.md` diz que nenhuma lógica se repete. O hash passa a ter um dono só, numa classe de ajuda do contexto certo, e os três usos leem dali, com um teste dos valores conhecidos do FNV-1a.

#### Acceptance criteria

- [ ] Um só FNV-1a na engine, usado pelos três lugares, com um teste dos valores conhecidos.

#### Attachments

- None

### KB-339

- **Title:** Medir e afinar a física 2D com várias threads contra o caso de 2500 corpos ativos
- **Status:** todo
- **Type:** improvement
- **Priority:** medium
- **Complexity:** 3
- **Progress:** Ainda não começou. A física 2D já roda cada passo da Box2D 3.2.0 em várias threads pelo `core::JobSystem`.
- **Parent:** [KB-004 · Recursos e problemas comuns de jogos 2D](#kb-004)

#### Description

A Haylen já roda as tarefas de cada passo da Box2D v3.2.0 nas threads do `core::JobSystem`, a partir de 1000 corpos acordados, com até 4 threads por padrão. O resultado é o mesmo, bit a bit, em qualquer número de threads. O benchmark de hoje cai de 2,12 ms com uma thread para 1,53 ms com quatro, numa pilha de 4000 caixas: 28% a menos.

Uma comparação pública mostra 40% a menos com 2500 corpos dinâmicos ativos e três threads de trabalho num Apple M5 Max, com passo variável e com física a 30 Hz e a 60 Hz. O esperado é medir esse mesmo caso no benchmark da Haylen, nos mesmos ritmos, e afinar o limite de corpos acordados, o tamanho dos pedaços e o número padrão de threads, para chegar a esse ganho ou passar dele. Os números de antes e depois ficam no guia, num Mac, num desktop x64 e num celular modesto.

#### Acceptance criteria

- [ ] O benchmark tem o caso de 2500 corpos ativos com passo variável, a 30 Hz e a 60 Hz, com uma e com várias threads.
- [ ] O ganho com várias threads chega a 40% ou passa disso, e os números estão no guia.

#### Attachments

- None

### KB-340

- **Title:** Máquinas de lote prontas para cada plataforma: Windows, Linux com GPU e Android
- **Status:** testing
- **Type:** improvement
- **Priority:** high
- **Complexity:** 5
- **Progress:** As máquinas de lote estão prontas e documentadas em `docs/tools/hardware-testing.md` (`5790e0b34`, `85a22be81`). Linux: uma imagem da AWS com as ferramentas da CI, o Android com os emuladores da CI e o cache de dependências aquecido, e um script que roda vários trabalhos de vários streams numa máquina spot de 64 GB, traz o log de cada passo ao Mac a cada minuto e apaga a máquina no fim. Windows: uma VM do Azure com uma GPU AMD, desalocada entre os lotes, que roda os testes de GPU de Direct3D 11 e 12, Vulkan e OpenGL na sessão de área de trabalho, onde passaram 171 testes em cada API. O cache de compilação da CI ignora a pasta do projeto (`c713cfa75`). Custo fixo: cerca de US$1,05 por mês da imagem e US$5,89 por mês do disco da VM. Falta provar um lote inteiro na máquina Linux, que o lote 2 faz.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

O dono decidiu que o código de cada plataforma é conferido numa máquina daquela plataforma, nunca por compilação cruzada, e que os lotes rodam de uma vez nessas máquinas. Para isso, cada plataforma ganha uma máquina de lote pronta.

Na nuvem, cada máquina tem um disco persistente com as ferramentas já instaladas e fica parada ou desalocada, então paga só o disco. Ela liga num ou dois minutos para um lote e desliga no fim. São elas:
  - uma VM Windows na Azure, com o Visual Studio, o CMake, o Ninja, o Python e o uv, e uma GPU onde o lote precisar;
  - uma instância Linux da AWS, com o GCC, o clang, o Vulkan e o OpenGL por software e o Chrome, e uma de GPU quando o lote precisar.

Os comandos de lote da ferramenta ligam a máquina, mandam a árvore, rodam a verificação daquela plataforma e trazem o resultado. Tudo fica documentado em `docs/tools/hardware-testing.md`, sem nomes de máquinas pessoais.

O sanitizer de threads do GCC 13 morre com "unexpected memory mapping" em kernels com muita entropia de ASLR, como o kernel 7.0 da AWS. A máquina Linux de lote deixa `vm.mmap_rnd_bits` em 28, como as imagens do GitHub, e `docs/tools/hardware-testing.md` explica isso.

Decisão do dono: ao fim de cada lote, antes de a máquina parar, o lote apaga as pastas de build do que testou e todo arquivo temporário que nenhum lote seguinte usa. Assim, o disco guarda só as ferramentas instaladas e não acumula trabalho velho que custa espaço.

#### Acceptance criteria

- [ ] Um lote do Windows compila e testa a engine com o MSVC numa máquina Windows de verdade, incluindo os testes de GPU do Direct3D 11 e 12.
- [ ] As máquinas da nuvem ficam paradas com o disco pronto, e um lote as liga, roda, limpa o build e os temporários e desliga.

#### Attachments

- None

### KB-341

- **Title:** Achar a causa da parada de 90 s do quadro na abertura de um app no simulador do iOS
- **Status:** blocked
- **Type:** bug
- **Priority:** high
- **Complexity:** 5
- **Unblock action:** Na próxima rodada de testes de UI da Apple que parar, ler a amostra da thread de quadro e o log do aparelho e corrigir a causa com um teste.
- **Blocker:** A causa só aparece numa nova ocorrência, que agora guarda a amostra do app e o log do aparelho.
- **Blocked from:** doing
- **Progress:** A parada não se repetiu: em 10 aberturas no simulador vazio da Apple TV, o motor começou entre 0,60 e 0,81 s, e o primeiro elemento da UI apareceu entre 3,83 e 4,16 s, sem nenhuma parada menor. O caso original aponta uma parada do simulador inteiro, porque a thread de quadro, o runner do XCUITest e a abertura do áudio ficaram em silêncio juntos, mas isso ainda não está provado. Desde `73286dd60`, toda rodada que falha guarda uma amostra do app e o log do aparelho.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

Num teste de UI do projeto de testes no simulador do iOS, o app abriu e a thread do quadro não rodou nenhum quadro por cerca de 90 s. O XCUITest esperou o elemento de busca do menu e terminou com "Timed out while evaluating UI query", e o engine só avisou que a saída de áudio não responde uns 90 s depois da primeira linha do log. Nesse run o simulador inteiro estava lento, mas um app nunca para de rodar quadros por 90 s, então a causa precisa aparecer. Em 20 runs seguidos o caso não voltou. O resultado e o log do simulador daquele run se perderam, porque o tooling apaga os resultados anteriores dos testes de UI.

#### Acceptance criteria

- [ ] O `haylen test --ui` guarda o pacote de resultado e o log do simulador de todo teste que falha, em vez de apagá-los no run seguinte.
- [ ] A causa da parada é achada e corrigida na raiz, ou provada como do simulador com o log dele, e um teste mostra que a thread do quadro não para na abertura.

#### Attachments

- None

### KB-342

- **Title:** Dois testes do Lua falham quando a máquina está carregada
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 4
- **Finished:** 2026-11-26
- **Progress:** Pronto em `bb0733e47`. `ExecutionBudgetTest`: o app criava um milhão de tabelas no início e passava do limite padrão de 5 segundos numa máquina carregada; no código antigo falhou 30 de 30 vezes com carga e o sanitizer de threads, com "ran for more than 5000 ms in \"start\"". Agora o app usa o maior limite de tempo permitido, 600 segundos, e só o limite de memória o para. `JobsLuaTest`: a espera tinha um teto de 5000 frames de 1 ms, que na prática era um limite escondido de uns 5 segundos de relógio; agora ela depende do número de passos dos jobs, e cada frame precisa avançar um job. Essa segunda causa vem da leitura do código, porque a versão antiga passou 30 de 30 vezes com a mesma carga. Com a correção, os dois testes passaram 30 de 30 vezes com carga no Linux, e o pacote inteiro passou no Windows com MSVC.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

Num gate do Linux com GCC e o sanitizer de threads, os testes `JobsLuaTest.SplitsLongWorkAcrossFrames` e `ExecutionBudgetTest.CountsOnlyTheMemoryThatStaysAfterACollection` falharam enquanto um build com o sanitizer de endereços carregava a mesma máquina, e passaram quando rodaram sozinhos. Um teste que depende de quanto a máquina está livre é instável, e o projeto não aceita teste instável: a causa precisa ser achada e corrigida na raiz, no teste ou no engine, sem afrouxar o teste nem aumentar tempos.

#### Acceptance criteria

- [x] A causa de cada falha é achada e explicada no card.
- [x] Os dois testes passam com a máquina carregada, num run com o sanitizer de threads ao lado de outro build pesado, sem limites de tempo maiores.

#### Attachments

- None

### KB-343

- **Title:** Os testes parametrizados têm nomes estáveis no CTest
- **Status:** done
- **Type:** bug
- **Priority:** medium
- **Complexity:** 2
- **Finished:** 2026-11-26
- **Progress:** Pronto em `c9330034b`. Até a versão 4.1, o CMake mantém o comentário `# GetParam() = <valor>` no nome dos testes de uma suite com gerador de nomes, e por isso o MSVC escrevia os bytes crus de `FailingCode` nesses nomes. As duas descobertas de testes agora usam `NO_PRETTY_VALUES` e `NO_PRETTY_TYPES`, o `PackageTest` ganhou um gerador de nomes, e uma regra do repositório falha em três casos: uma suite de valores sem gerador, uma suite de tipos com gerador, ou uma descoberta que imprime valores. As suites de tipos, como `SpatialStructureTest`, ficam com nomes numerados e fixos, como `<0>`, porque o CMake 4.1 quebra o nome de uma suite de tipos com gerador. O KB-351 cuida dos nomes legíveis delas. Verificado no Windows com MSVC: os 3330 nomes do `ctest -N` não trazem `GetParam`, bytes crus nem `TypeParam`.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

No Windows com MSVC, o CTest dá aos testes `Callbacks/ErrorReportTest.*` nomes feitos dos bytes crus do parâmetro `FailingCode`, como `56-byte object <DC-EF C6-0C F7-7F ...>`, com ponteiros e o preenchimento do MSVC. O `gtest_discover_tests` troca o índice pelo valor impresso, e o parâmetro não tem nome, então o nome do teste muda a cada build. Um nome que muda quebra a comparação entre runs, os shards e a busca de um teste pelo nome.

#### Acceptance criteria

- [x] Todo teste parametrizado do engine tem um nome de parâmetro legível e fixo, dado por um gerador de nomes ou por `PrintTo`.
- [x] Um teste da tooling ou do repositório falha se um nome de teste listado pelo CTest trouxer bytes crus de um objeto.

#### Attachments

- None

### KB-344

- **Title:** Os testes não deixam pastas temporárias para trás e não engolem o erro de apagá-las
- **Status:** done
- **Type:** bug
- **Priority:** medium
- **Complexity:** 3
- **Finished:** 2026-11-26
- **Progress:** Pronto em `aa9bc1168`. `TemporaryDirectory` agora faz o teste falhar com o caminho e o motivo do sistema quando a pasta não sai. O `ReleaseStreamingTest` herda primeiro de `test::ReleaseFixture`, porque a voz do mixer segurava o shard e o manifesto. A cópia da biblioteca nativa fica numa pasta da árvore de build, porque o engine mantém as bibliotecas carregadas até o fim do processo. Os testes do player guardam os dados do usuário numa pasta temporária. O `CrashGuardTest` só cria pastas nos testes que escrevem relatório. Os testes de fontes do sistema usam `TemporaryDirectory`. O `NativeLibrariesTest` compara caminhos com `std::filesystem::equivalent`, para funcionar com um link simbólico. Verificado com um diagnóstico de arquivos abertos no Linux: nenhum teste deixou arquivo aberto ao terminar. No Windows com MSVC os 3330 testes passaram, e o `%TEMP%` ficou só com o lock do `uv`, que a ferramenta cria fora dos testes.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

No Windows, todo `haylen test` deixa pastas `haylen-test-*` de `test::TemporaryDirectory` no `%TEMP%`, e o destrutor ignora o erro de `remove_all`, então nada avisa. O `NativeLibrariesTest.SearchesAddedFoldersBeforeThePlatformFolders` mantém a `native_copy.dll` carregada, o `ReleaseFixture` deixa um shard `.hpak` e o `content.hmanifest` abertos depois da fixture, e os `PlayerTests` deixam `%TEMP%\haylen-player-tests`. Um erro engolido esconde um arquivo que ficou aberto, e o projeto não aceita erro escondido.

#### Acceptance criteria

- [x] Cada teste fecha o que abriu antes de a pasta temporária sair, e a biblioteca nativa é descarregada.
- [x] Uma pasta temporária que não sai faz o teste falhar com o caminho e o motivo, em vez de ser ignorada.
- [x] Um `haylen test` no Windows termina sem deixar nada no `%TEMP%`.

#### Attachments

- None

### KB-345

- **Title:** Os builds de Linux linkam com o lld, que usa muito menos memória que o ld do GNU
- **Status:** testing
- **Type:** improvement
- **Priority:** medium
- **Complexity:** 4
- **Progress:** No `main` em `3f955bc73`: o Linux compila com Clang e linka com `lld`, o Release usa thin LTO, o TSan do Clang usa o runtime compartilhado com a pasta dele no rpath, o `doctor` confere o Clang, o `lld` e o `llvm-ar`, e o pool de links usa as medidas do `lld`, com que uma máquina de 16 GB linka o ASan com informação de debug completa. Os lotes 9, 11 e 12 provaram tudo isso. Falta a matriz completa da CI confirmar o Clang 18, o mais antigo que os docs nomeiam. O teste de `haylen engine consumers` recebe o Clang que lê em vez das ferramentas da máquina, em `b76872791`, porque o job de formato e ferramentas do CI não tem o `lld`.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

As medições do pool de links mostraram que o ld do GNU gasta 12,2 GiB para linkar o `haylen-lua-tests` com o sanitizer de endereços e as linhas de debug, 18,6 GiB com o debug completo, 7,6 GiB com o sanitizer de threads e 4,3 GiB em Release com otimização no link. Com isso, uma máquina de 16 GB linka um programa por vez com os sanitizers e não consegue linkar o build de debug completo com o sanitizer de endereços. O Android já linka com o lld, em 1,3 GiB. Os builds de Linux, com GCC e com clang, passam a usar o lld onde ele existe, como os projetos grandes de C++ fazem, e o pool de links mede de novo a memória de cada tipo de link.

#### Acceptance criteria

- [ ] Os builds de Linux com GCC e com clang linkam com o lld, e a tooling e a CI o instalam.
- [ ] O pool de links tem a memória medida de novo para o lld, e o `build.md` traz os números.
- [ ] Uma máquina de 16 GB linka o build com o sanitizer de endereços e o debug completo.

#### Attachments

- None

### KB-346

- **Title:** Um dia de Mac na nuvem por mês roda de uma vez todo o lote pesado da Apple
- **Status:** todo
- **Type:** improvement
- **Priority:** medium
- **Complexity:** 5
- **Progress:** A AWS aprovou a cota de um host dedicado Mac M4 em us-east-1. Falta montar o roteiro do dia e juntar o lote antes do aluguel.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

O dono decidiu que o Mac da nuvem é alugado no máximo um dia por mês, porque a AWS cobra no mínimo 24 horas por host de Mac. O Mac local continua fazendo o trabalho de todo dia, um build por vez. O dia de Mac na nuvem roda de uma vez o lote pesado da Apple que se acumulou: os testes de UI em vários simuladores ao mesmo tempo, as fatias de todas as plataformas da Apple, os benchmarks do Metal, as investigações que pedem muitas repetições, como a do KB-341, e o que mais precisar de um Mac rápido. Para não perder horas do dia alugado, o lote fica pronto antes: a lista do que roda, os pacotes do código, os scripts que montam o Xcode e as ferramentas, e o roteiro de limpeza e de liberação do host no fim.

#### Acceptance criteria

- [x] A cota de um host de Mac está aprovada na AWS.
- [ ] O roteiro do dia está pronto antes do aluguel: a lista do lote, os pacotes e os scripts de montagem, execução, coleta e liberação.
- [ ] O dia roda o lote inteiro e libera o host ao fim das 24 horas, com o custo anotado.

#### Attachments

- None

### KB-347

- **Title:** As informações de debug guardam caminhos relativos, como os nomes de arquivo das macros
- **Status:** testing
- **Type:** improvement
- **Priority:** medium
- **Complexity:** 5
- **Progress:** No `main` em `8f3b0070a`, com a decisão do dono pela opção A: os objetos nomeiam as pastas da máquina como `engine/`, `build/`, `deps/` e `packages/`, os apps mapeiam também `sdk/` e `app/`, o `ObjectPathsTest` roda onde o compilador remapeia todo caminho, e a verificação de Release do Linux confere o executável entregue e o seu arquivo de debug. Três árvores em pastas diferentes deram objetos idênticos, e a segunda árvore pegou todo objeto do cache. O gdb e o lldb acham as fontes. O ASan, o bitcode do LTO e o MSVC são lacunas documentadas no `build.md`, e a Apple, o Android e a web seguem no [KB-407](#kb-407). Falta a matriz completa da CI.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

O `engine/cmake/haylen-release.cmake` já troca, nas macros como `__FILE__`, a raiz da engine por `engine/`, a árvore de build por `build/` e o cache de dependências por `deps/`. As informações de debug ainda guardam os caminhos absolutos, então os objetos de um worktree carregam o caminho dele, o cache de compilação só os reaproveita com `SCCACHE_BASEDIRS`, e um objeto que veio de outra pasta mostra no depurador e nos relatórios o caminho dessa outra pasta. A engine passa a mapear da mesma forma os caminhos das informações de debug, com `-fdebug-prefix-map` no clang, no GCC e no Emscripten e `/pathmap` no MSVC.

A medição do cache no Mac mostrou que as dependências acertam entre worktrees, mas as fontes da própria engine erram sempre, porque o que o cache confere guarda o caminho absoluto da pasta; o mapeamento dos caminhos resolve também isso.

#### Acceptance criteria

- [ ] Nenhum objeto dos builds em que o compilador remapeia todo caminho (Debug, RelWithDebInfo, sanitizer de threads e a checagem do GCC) guarda um caminho absoluto de fonte, e um teste confere isso. A verificação de todo build de Release confere que o binário entregue e os seus símbolos não nomeiam nenhuma pasta da máquina. O nome de módulo do AddressSanitizer e o bitcode do LTO, que nenhum Clang lançado remapeia, ficam como lacuna documentada no `build.md`, e a engine adota o `-fsanitize-prefix-map` quando um Clang lançado o tiver.
- [ ] A verificação de Release continua resolvendo `haylen::core::Engine::frame` em arquivo e linha pelo `atos`, pelo DbgHelp, pelo pyelftools e pelos source maps da web.
- [ ] O lldb, o gdb e o Visual Studio acham as fontes nos builds de Debug, pela configuração que a documentação descreve, e os relatórios dos sanitizers e de crash continuam legíveis.
- [ ] Worktrees, a CI e as máquinas de lote reaproveitam os objetos uns dos outros sem configuração extra do cache.

#### Attachments

- None

### KB-348

- **Title:** Todo tipo de uma dimensão leva 2D ou 3D no nome, no C++ e no Lua
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 8
- **Progress:** O AGENTS.md já tem a regra nova. Os streams que estão abertos dão a dimensão aos tipos que criam, e este cartão cobre os tipos que já estão no `main`.
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

O dono decidiu que os nomes de todos os tipos de uma dimensão são consistentes: todo tipo de uma pasta `2d` ou `3d`, a geometria de uma dimensão em `haylen::math` e os plugins de uma dimensão levam `2D` ou `3D` no nome, mesmo quando a outra dimensão não tem um tipo igual, no C++ e no Lua. Assim somem as misturas de hoje, como `Skeleton3D` ao lado de `Pose` e `Skin`, ou `Sphere` e `Frustum` sem a dimensão. `Vec2`, `Vec3`, `Vec4`, `Mat3`, `Mat4` e `Quat` ficam como são, pela convenção das linguagens de shader. Os tipos internos das pastas `2d` e `3d` levam a dimensão também, e a classe que liga um tipo ao Lua tem o nome do tipo seguido de `Binding`, como `Body3DBinding` e `World2DBinding`. Código, testes, docs, samples e templates usam só os nomes com a dimensão.

#### Acceptance criteria

- [ ] Todo tipo das pastas `2d` e `3d` da engine e da camada Lua, e a geometria de uma dimensão em `haylen::math`, leva `2D` ou `3D` no nome em C++ e em Lua.
- [ ] Os samples, os templates, os testes e os docs usam os nomes com a dimensão, e uma busca não acha nenhum tipo de uma dimensão sem ela.
- [ ] Um teste do repositório falha num tipo de uma pasta `2d` ou `3d` ou num tipo Lua de um módulo 2D ou 3D sem a sua dimensão.

#### Attachments

- None

### KB-349

- **Title:** Os testes de UI do iOS na CI dizem por que o simulador parou, em vez de falhar ao desligá-lo
- **Status:** testing
- **Type:** bug
- **Priority:** high
- **Complexity:** 3
- **Progress:** Na `main` (`73286dd60`). Um simulador já desligado não é desligado de novo, então o erro verdadeiro continua visível. A espera diz por que acabou e em que estado o simulador estava. Cada rodada de testes de UI da Apple que falha guarda a sua pasta de resultados, com o result bundle, o log unificado do aparelho, o CoreSimulator.log, os relatórios de crash e uma amostra do app, e a CI mantém essa pasta como artefato. O teste foi feito de verdade num simulador de iPhone vazio, com uma falha forçada. Falta a próxima ocorrência na CI mostrar a causa com esses logs.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

Na execução completa 45888323959 do `main`, o job dos testes de UI do iOS ligou o simulador "iPhone 18 Pro", que respondeu que já estava ligado, e ficou cinco minutos esperando a central de notificações. Nesse tempo o simulador desligou sozinho, e o `haylen test --ui` falhou ao tentar desligar um simulador já desligado ("Unable to shutdown device in current state: Shutdown"), sem dizer por que a espera acabou nem que o simulador tinha parado. Duas coisas faltam: a causa de o simulador parar, lida nos logs dele, e o tooling que diz o que aconteceu, guarda os logs do simulador e não falha ao desligar um aparelho que já está desligado.

#### Acceptance criteria

- [ ] A espera pela central de notificações, quando acaba, diz qual estado o simulador tinha e guarda os logs dele com o resultado do teste.
- [ ] Desligar um simulador que já está desligado não é um erro do tooling, e um teste do pytest prova isso.
- [ ] A causa de o simulador parar está achada nos logs e corrigida na raiz, ou provada como do runner com o log dele.

#### Attachments

- None

### KB-350

- **Title:** A leitura de um render target de volume segue o mesmo contrato em todo dispositivo de GPU
- **Status:** done
- **Type:** bug
- **Priority:** medium
- **Complexity:** 3
- **Finished:** 2026-11-30
- **Progress:** Entregue em `7c09b2940`. A barreira de uma textura 3D cobre todas as fatias no Vulkan, e a leitura da primeira fatia passa no Vulkan, no OpenGL, na web, no Android, no Metal e no Direct3D 11 e 12 com o WARP, cada regressão falhando sem a correção.
- **Parent:** [KB-006 · Fechamento da plataforma em SDL3 e da RHI](#kb-006)

#### Description

Durante o KB-055, os streams que escreveram os dispositivos viram que o Direct3D 11 e o 12 recusam a leitura de um render target de volume, enquanto os outros dispositivos a aceitam. Um contrato de `gpu::Device` que muda de um dispositivo para outro sem uma capacidade que o diga é um defeito: ou os dispositivos do Direct3D passam a ler uma fatia do volume, como as APIs permitem com uma cópia para um buffer de leitura, ou a leitura de volumes vira uma capacidade com a recusa clara e a documentação da API que a força.

#### Acceptance criteria

- [x] Todo dispositivo lê um render target de volume do mesmo jeito, ou uma capacidade diz onde não lê, com a recusa e a linha no `rhi.md`.
- [x] Um teste de GPU lê uma fatia de um volume em toda API que a CI roda, e o dispositivo nulo segue a mesma regra.

#### Attachments

- None

### KB-351

- **Title:** As suites de testes de tipos têm nomes legíveis no CTest
- **Status:** todo
- **Type:** improvement
- **Priority:** low
- **Complexity:** 2
- **Progress:** Ainda não começou.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

O KB-343 deixou fixos os nomes de todos os testes parametrizados no CTest. As suites de testes de tipos, como `SpatialStructureTest`, ainda saem numeradas, com nomes como `<0>`, `<1>` e `<2>`, porque o CMake 4.1 quebra o nome de uma suite de tipos que tem gerador de nomes. Quando todo CMake que o projeto aceita fizer isso direito, cada suite de tipos ganha um gerador de nomes, e a regra do repositório passa a exigir esse gerador.

#### Acceptance criteria

- [ ] Toda suite de testes de tipos do engine tem nomes legíveis e fixos no CTest, em todos os compiladores.
- [ ] A regra do repositório exige o gerador de nomes nas suites de tipos.

#### Attachments

- None

### KB-352

- **Title:** A navegação 3D tem uma corrida entre threads ao assar a navmesh em segundo plano
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-27
- **Progress:** A causa: `indexBake` lia `bake->state->columns.size()` a cada volta, enquanto o job da última coluna movia o estado para a malha entregue. A correção conta as colunas uma vez antes do primeiro job, sem trava (`9bfd40dd1`), com o teste `NavMesh3DTest.BakesInJobsMeshesWhoseOnlyColumnFinishesBeforeTheJobThatPostedIt`. Entregue em `cdaeb29de`, com o lote 6 do Linux verde em clang, GCC e nos sanitizers de endereços e de threads, e o teste mostrou a corrida no código antigo.

#### Description

O teste `Navigation3DLuaTest.BakesInTheBackground` falha com o sanitizer de threads do GCC. Um job escreve o `std::unique_ptr` do estado da navmesh em `NavMesh::State::deliverBake` (`engine/src/3d/navigation/NavMeshState.cpp:146`), e outro job lê o mesmo ponteiro em `indexBake` (linha 114). O estado de um bake precisa ter um dono de cada vez, ou passar pela conclusão do job na thread de frame, como dizem as regras de threads do `AGENTS.md`.

#### Acceptance criteria

- [x] A causa é corrigida na raiz, sem uma trava que só esconda a corrida.
- [x] Um teste de regressão falha com o sanitizer de threads no código antigo e passa no novo.
- [x] O commit passa no Linux com clang, com GCC e com os sanitizers de threads e de endereços.

#### Attachments

- None

### KB-353

- **Title:** Plugin de webview, que mostra páginas web e roda JavaScript dentro da app
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Dependencies:** [KB-282](#kb-282), pelos pontos de extensão que um plugin de webview precisa da engine.

#### Description

Pedido do dono: um plugin nativo de webview no repositório irmão de plugins, para a app mostrar uma página web ou um jogo HTML5, notícias, telas de login, páginas de suporte e conteúdo da loja, e rodar JavaScript nessa página, com troca de mensagens nos dois sentidos entre o JavaScript da página e o Lua da app.

Antes de desenhar, o stream estuda o código fonte dos plugins de webview das engines líderes e das bibliotecas abertas mais usadas, o que cada uma faz bem e onde falha, e o plugin da Haylen tem que ser mais completo e mais natural de usar que todos eles. Nos desktops, a base preferida é a biblioteca C++ de código aberto que embrulha a webview do próprio sistema (WebView2 no Windows, WKWebView no macOS e WebKitGTK no Linux), sem embutir um navegador. No iOS, iPadOS, Mac Catalyst e visionOS o plugin usa `WKWebView`, no Android `android.webkit.WebView`, e na web um `iframe` com as restrições do navegador. O tvOS não tem webview, e a chamada falha com `unsupported` e uma frase.

O plugin cobre:
- abrir uma vista por URL ou por HTML local do pacote, num retângulo da tela que segue o layout, a área segura e a rotação, ou em tela cheia;
- mostrar, esconder, fechar, navegar para trás e para frente e recarregar;
- os eventos de carregamento, de erro e de mudança de URL, e a recusa de URLs fora de uma lista que a app define;
- rodar JavaScript e receber o resultado numa promise;
- mensagens do JavaScript para o Lua e do Lua para o JavaScript;
- cookies e dados limpos a pedido;
- fundo transparente;
- o foco, o teclado do sistema e o botão voltar do Android;
- abrir os links externos no navegador do sistema.

Tudo assíncrono, com `owner`, como a política de API pede. Ele usa só o contrato de plugins e as APIs públicas da engine, e qualquer falta da engine vira um ponto de extensão, pelo KB-282.

#### Acceptance criteria

- [ ] O estudo dos plugins de webview das engines líderes e das bibliotecas abertas está registrado no repositório de plugins, com o que o plugin da Haylen faz melhor.
- [ ] O plugin funciona com a mesma API Lua no Windows, macOS, Linux, iOS, iPadOS, Mac Catalyst, visionOS, Android e web, e o tvOS falha com `unsupported`.
- [ ] O JavaScript da página e o Lua trocam mensagens nos dois sentidos, e o resultado de um script volta numa promise.
- [ ] Um sample e testes de UI automáticos em cada plataforma mostram uma página local, uma página remota, uma mensagem em cada sentido e o voltar do Android.
- [ ] O README do plugin traz a API Lua completa e a configuração de cada plataforma.

#### Attachments

- None

### KB-354

- **Title:** O pacote pronto do OpenSSL que o Varn importa é achado pelo `find_package` no Windows
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-11-27
- **Progress:** Pronto. O Varn `03f3d7abb` grava, na importação do pacote do OpenSSL, o mesmo redirecionamento de `find_package` que um build na árvore grava, com o arquivo de versão. A CI do Windows do Varn ganhou uma checagem que falha sempre que o `FindOpenSSL` do sistema responde no lugar do pacote. A Haylen usa esse pin (`cd8aa5777`). Na VM Windows da Azure, um lote com o cache de pacotes ligado compilou e passou em todas as APIs. Todas as rodadas do Varn passaram: Windows, Linux, macOS, Apple, Android, WebAssembly, Apps e a release.

#### Description

Com o cache de pacotes do Varn (`VARN_PACKAGE_CACHE`), um build no Windows com MSVC para no configure do Poco: "Could NOT find OpenSSL (missing: OPENSSL_CRYPTO_LIBRARY)". O pacote está inteiro. Quando o OpenSSL compila na árvore, a receita o declara com `OVERRIDE_FIND_PACKAGE`, e o `find_package(OpenSSL)` do Poco cai no redirecionamento que o CMake grava em `pkgRedirects`. Já a importação do pacote pronto (`varn_import_openssl_package`) só preenche as variáveis do `FindOpenSSL` e os alvos importados. No MSVC, o `FindOpenSSL` ignora o `OPENSSL_CRYPTO_LIBRARY` em cache e procura a biblioteca só nas pastas de instalação do sistema. O Linux e o macOS passam porque, fora do MSVC, o `FindOpenSSL` mantém os valores em cache.

#### Acceptance criteria

- [x] A importação do pacote grava o mesmo redirecionamento de `find_package` que um build na árvore grava, com o arquivo de versão, em todas as plataformas.
- [x] Um teste do Varn importa o pacote no Windows com MSVC e configura um projeto que chama `find_package(OpenSSL REQUIRED)`, sem depender de um OpenSSL instalado na máquina.
- [x] A Haylen atualiza o pin do Varn, e um lote da VM Windows com o cache de pacotes ligado compila e passa.

#### Attachments

- None

### KB-355

- **Title:** Nenhum objeto compilado guarda um caminho absoluto da árvore, para o cache do compilador valer entre pastas
- **Status:** testing
- **Type:** bug
- **Priority:** high
- **Complexity:** 4
- **Progress:** Entregue em `78f348cc2`. Os testes acham os seus caminhos num arquivo que o build escreve, e nenhuma definição leva um caminho da árvore. A prova roda no Windows, onde o sccache do MSVC tira o `/D` do hash: no `main` antigo a segunda árvore nomeava 11 vezes os dados da primeira, e com a correção nenhuma vez, com 3417 testes do MSVC verdes. No Linux, as duas árvores com um cache só passaram. Falta a matriz completa da CI rodar os testes de GPU do Android e do iOS.

#### Description

O cache do compilador (sccache com `SCCACHE_BASEDIRS`) tira a pasta da árvore do hash de cada compilação, para que worktrees, máquinas de lote e a CI dividam os objetos. Um objeto que guarda um caminho absoluto da árvore numa definição do compilador sai do cache com o caminho de outra pasta. Numa máquina Windows da Azure, os testes de cena de referência da GPU procuraram `shapes.png` na pasta de outro job e falharam. As definições com caminhos absolutos estão em `engine/tests/CMakeLists.txt`, que define `HAYLEN_TOOLING_ROOT`, `HAYLEN_TEST_*`, `HAYLEN_DOCS_DIR`, `HAYLEN_NATIVE_*` e as pastas do player, e em `engine/tests/gpu/gpu-tests.cmake`, que define `HAYLEN_GPU_REFERENCES_DIR` e `HAYLEN_GPU_TEST_OUTPUT`. A correção é na raiz: os programas acham esses caminhos na hora de rodar, por um arquivo que o CMake gera ao lado de cada executável, e nenhuma compilação leva a pasta da árvore. Nada que só esconda o problema, como tirar as pastas base do cache.

#### Acceptance criteria

- [x] Nenhuma definição de compilação do engine, dos testes ou das ferramentas leva um caminho absoluto da árvore ou da pasta de build.
- [ ] Os testes acham os seus dados, as referências da GPU, a biblioteca nativa e as pastas do player na hora de rodar, em todas as plataformas e nos testes de GPU do Android, do iOS e da web.
- [x] Uma regra do repositório falha numa definição de compilação que leve `CMAKE_CURRENT_LIST_DIR`, `CMAKE_SOURCE_DIR`, `CMAKE_BINARY_DIR` ou um caminho parecido.
- [x] Duas árvores em pastas diferentes que dividem o cache rodam os testes de GPU das duas sem falha.

#### Attachments

- None

### KB-356

- **Title:** A leitura de um render target que o contexto do OpenGL não entrega falha com a frase certa também no primeiro uso da GPU
- **Status:** done
- **Type:** bug
- **Priority:** medium
- **Complexity:** 3
- **Finished:** 2026-11-30
- **Progress:** Entregue em `bb8c3c78f`. A causa: o teste consultava a cópia 300 vezes sem nunca esperar a GPU, e um driver que termina a cópia só quando a CPU espera nunca a entregava no tempo, como na primeira execução depois do boot na AMD da Azure. O teste agora espera uma cerca posterior, e um teste força esse driver, falhando sempre no código antigo. Passou cinco de cinco na Azure com os caches de shader limpos e no Linux.

#### Description

Na VM Windows da Azure com a GPU AMD, no primeiro run depois do boot e com o cache de shaders do driver vazio, o teste `Flavours/OpenGlDeviceTest.FailsAReadbackWhoseBufferTheContextCannotHandOver/OpenGl` levou 4821 ms e recebeu uma falha vazia em vez de "The GPU could not hand over the pixels of a render target." (`DeviceTests.cpp:201`). Nos quatro runs seguintes ele passou em 63 ms. Um teste que depende do cache do driver é instável. A causa precisa ser achada e corrigida na raiz, sem afrouxar o teste nem aumentar tempos.

#### Acceptance criteria

- [x] A causa é achada e explicada no cartão, com o cache de shaders do driver limpo antes de cada run.
- [x] O teste passa em vários runs seguidos, cada um com o cache do driver vazio, na GPU AMD da Azure.

#### Attachments

- None

### KB-357

- **Title:** Uma arquitetura de nós só para o 2D e o 3D, com um núcleo comum e componentes abertos
- **Status:** doing
- **Type:** refactor
- **Priority:** high
- **Complexity:** 9
- **Progress:** O desenho está aprovado. Um núcleo sem dimensão em `haylen::nodes` guarda a hierarquia, os handles, nomes e caminhos, etiquetas, eventos, modos de processo, os componentes com o passo de cópia, as descrições em JSON e os prefabs. O 2D e o 3D só acrescentam a sua transformação, a propagação em paralelo e os seus componentes. O conteúdo do 2D vira componentes de graphics2d, particles2d e physics2d, com um desenhável por nó. Haverá um só asset `.prefab` com a chave `dimension`, e a API Lua terá a mesma forma nas duas dimensões. A implementação começa quando o passo de cópia estiver na `main`.
- **Dependencies:** [KB-156](#kb-156) e [KB-157](#kb-157), pelo passo de cópia de componentes; a fronteira do quadro do [KB-076](#kb-076); [KB-363](#kb-363), [KB-364](#kb-364), [KB-365](#kb-365) e [KB-368](#kb-368); e, para o componente de corpo do 2D, [KB-367](#kb-367) e [KB-374](#kb-374).

#### Description

Pedido do dono: os nós do 2D e do 3D precisam ser organizados do mesmo jeito, sem nada confuso, e a arquitetura pode mudar inteira, sem manter compatibilidade com o código anterior.

Hoje os dois não batem. O nó 2D (`nodes2d`) tem um conteúdo fechado, que é um sprite, texto, moldura ou partículas escolhido numa lista fixa do código, mais uma ligação de física, além de prefabs e de um serializador. Um plugin não consegue acrescentar um tipo de conteúdo. O nó 3D (`nodes3d`) tem componentes abertos, com registro de tipos, pools, cópia para clones e salvar e carregar, mas não tem prefabs. Os tipos 2D ainda não levam o sufixo da dimensão.

O desenho segue as engines líderes, em que os nós das duas dimensões dividem uma base:
- Um núcleo sem dimensão num contexto próprio, `haylen::nodes`, com a hierarquia, os handles com geração, nomes e caminhos, grupos e etiquetas, eventos e sinais com dono, modos de processo, os componentes (tipos, registro, pools, store, passo de cópia para clones), salvar e carregar em JSON e prefabs.
- O 2D e o 3D só acrescentam a transformação da sua dimensão, a propagação em paralelo e os seus componentes.
- O conteúdo do 2D vira componentes registrados como qualquer outro: sprite, texto, moldura, partículas e corpo. Plugins registram os seus tipos nas duas dimensões.

Todo tipo das duas dimensões leva `2D` ou `3D`, como o [KB-348](#kb-348) pede. A API Lua de `haylen.nodes2d` e de `haylen.nodes3d` tem a mesma forma, e o que é comum tem o mesmo nome. Nada fica para trás: o código antigo sai, e os samples, o projeto de testes, os docs e as referências mudam no mesmo bloco. Os componentes prontos de corpo, agente e obstáculo do [KB-144](#kb-144) são feitos já no modelo novo.

#### Acceptance criteria

- [ ] O núcleo comum existe em `haylen::nodes`, sem depender do 2D nem do 3D, e o 2D e o 3D o usam sem duplicar código.
- [ ] O conteúdo do 2D é feito de componentes abertos, e um plugin registra um tipo de componente nas duas dimensões pelo mesmo contrato, com um teste de cada.
- [ ] Prefabs, salvar e carregar e clones funcionam igual nas duas dimensões.
- [ ] Todo tipo de nó das duas dimensões leva o sufixo da dimensão, e as APIs Lua têm a mesma forma.
- [ ] Os samples, o projeto de testes, os benchmarks, os docs e as referências usam só o modelo novo, sem alocação por quadro e sem perder desempenho nos benchmarks de nós.

#### Attachments

- None

### KB-358

- **Title:** Revisão profunda da organização da engine inteira, para crescer certo
- **Status:** doing
- **Type:** epic
- **Priority:** critical
- **Complexity:** 10
- **Progress:** As oito revisões terminaram, e os seus achados estão nos cartões [KB-359](#kb-359) a [KB-403](#kb-403), em dez ondas que não mexem no mesmo código ao mesmo tempo. Os achados da fronteira do quadro ficam com o stream do renderer 3D, e os da física 3D com o branch do physics3d. Os 223 achados e as 137 regras checáveis do `AGENTS.md` estão todos ligados a um cartão ou a um stream.

#### Description

Pedido do dono: a organização é uma regra central do projeto, e a hora de organizar tudo é agora, antes de o projeto crescer mais. Tudo que estiver confuso, com pastas fora do lugar, peças divergentes entre partes que deviam ser iguais, dois jeitos de fazer a mesma coisa ou nomes que não seguem as regras, é revisto a fundo e corrigido na raiz, sem manter compatibilidade com o código anterior.

A revisão cobre:
- a árvore de pastas, os namespaces e os arquivos contra o `AGENTS.md`;
- cada par de contextos 2D e 3D (nós, física, animação, partículas, iluminação, navegação, espacial, procedural e gráficos), com nomes, formas de API e conceitos que deviam ser iguais;
- as camadas do núcleo, da plataforma, da GPU e de graphics, com duplicações e caminhos paralelos;
- a camada Lua e a consistência da API, com nomes, opções, eventos e donos;
- o tooling em Python e a árvore de docs.

O [KB-357](#kb-357), da arquitetura de nós, e o [KB-348](#kb-348), dos sufixos de dimensão, fazem parte deste esforço.

#### Acceptance criteria

- [ ] Cada achado das cinco revisões tem um cartão com o arquivo e a linha, o motivo e o desenho certo.
- [ ] Os cartões de refatoração estão em ordem, sem conflito com o trabalho aberto, e cada um termina com o código antigo removido.
- [ ] O `AGENTS.md` descreve a organização final e tem as regras e os testes do repositório que impedem a divergência de voltar.

#### Attachments

- None

### KB-359

- **Title:** Todo Python do repositório segue as regras do código, com o Ruff e o `ArchitectureTest`
- **Status:** done
- **Type:** refactor
- **Priority:** medium
- **Complexity:** 5
- **Finished:** 2026-11-30
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)
- **Progress:** No `main` de `46fe2a462` a `0508b6878`: erros com o sufixo `Error`, constantes mutáveis com `ClassVar`, funções aninhadas dos testes nas suas classes, o pacote `haylen_art`, todo script de amostra numa classe, a biblioteca de efeitos em JSON, o port de teste num pacote só, a checagem de formato do plugin gerado e os erros tipados no lugar das exceções nativas. O lote 7 passou nos oito commits com clang e GCC, e a cabeça passou no format, no pytest, no `haylen test --port` e na prova do port externo. Os empacotadores de arte quebrados voltaram a funcionar, com o `PythonNamesTest` como regressão.

#### Description

O Ruff e o `ArchitectureTest` só olham `tools/haylen` e `tools/tests`. Os 33 scripts de `samples/*/tools`, o pacote `testport` e o `report.py` de `.github/actions/compiler-cache` ficam de fora, com funções livres, variáveis de módulo, `from __future__`, 36 `# noqa` depois de um `sys.path.insert` e a mesma lógica de imagem copiada em seis scripts. O `pyproject.toml` ignora `E501`, `N818` e `RUF012` no projeto inteiro. Há dois ports de teste e dois apps de port, com faixas de `uv_build` que não batem com a da raiz, e nada formata o C++ e o Objective-C que o `plugin new` escreve.

Desenho:
- Cada script é uma classe com um `main` estático, chamado da guarda `__main__`.
- As ajudas de arte viram o pacote `tools/art/`: os codecs de PNG e JPEG, os quadros de sprite, a classe `PaintedSheet` (chave magenta, cobertura, corte, limites e escala), os dois checadores com as suas listas e o escritor de glTF. Os scripts rodam com `uv run python -m`, sem `sys.path` e sem `noqa`. O `tile-strip.py` vai para `samples/tests/tools/`.
- A lista de regras ignoradas do Ruff fica vazia: os erros levam o sufixo `Error`, as constantes de classe levam `ClassVar`, e o tamanho da linha é do formatador.
- Um só port de teste em `engine/tests/data/port`, com um pacote Python que registra o engine port e o backend, e um só app, usado por `haylen test --port` e por `tools/tests/extensions`, com uma faixa de `uv_build`.
- Um pytest gera um plugin com o `PluginScaffold` numa pasta temporária e roda a checagem de formato no resultado.
- Todo `raise` usa um erro de `haylen.core.errors`, e nenhuma função fica aninhada, também em `tools/tests`.

Achados cobertos: T-013, T-014, T-015, T-028, L-003 (pastas), P9b (regras) e as linhas 3 (a parte do Python) e 118 a 121 das regras.

#### Acceptance criteria

- [x] O Ruff e o `ArchitectureTest` cobrem todo `.py` rastreado, e o `pyproject.toml` não ignora nenhuma regra.
- [x] Os scripts das amostras são classes que usam o pacote `haylen_art`, e geram os mesmos arquivos byte a byte.
- [x] Um só port de teste, num pacote Python só, serve o `haylen test --port` e o `tools/tests/extensions`, com um app que confere o runtime e outro que confere o caminho completo com o backend externo.
- [x] O código que o `plugin new` gera passa na checagem de formato num pytest.
- [x] O código antigo saiu, sem `sys.path`, `noqa` ou script duplicado.
- [x] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [x] Um teste do repositório falha num `.py` rastreado fora das regras ou numa regra ignorada do Ruff.

#### Attachments

- None

### KB-360

- **Title:** O repositório diz só o que existe, sem sobras, e as regras que já valem ganham guarda
- **Status:** doing
- **Type:** task
- **Priority:** high
- **Complexity:** 4
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)
- **Progress:** As guardas, os fatos e os docs estão no `main` em `fe0a57b40`, com o lote Linux verde. Faltam o `REVISAO-GERAL.md`, a sua linha em `.git/info/exclude`, o `__pycache__/` da raiz e a pasta vazia `engine/platform/android/haylen/src/main/kotlin/`, que ficam fora do Git na pasta principal e esperam o dono apagar.

#### Description

O `AGENTS.md` e os docs dizem coisas que não existem e calam coisas que existem: a lista de ganchos de plugin não tem o `lateUpdate`, o `engine/src/xr/` aparece como se existisse, o `build.md` fala de "uma dependência" do pacote, o layout não lista `engine/platform/windows/`, o executor de testes de UI do Windows nem os módulos do topo de `tools/haylen`. Na raiz sobram o `REVISAO-GERAL.md` (com as linhas mortas de `.git/info/exclude`) e um `__pycache__/` de scripts que não existem. Muitas regras do `AGENTS.md` valem hoje sem um teste que as guarde, e vários testes de regra deixam formas da violação passar.

Desenho:
- O `REVISAO-GERAL.md` sai, porque os seus itens abertos são os cartões do [KB-358](#kb-358), com as linhas de `.git/info/exclude` e o `__pycache__/` da raiz.
- O `AGENTS.md` e os docs dizem só o que existe: o `lateUpdate`, a pasta `engine/platform/windows/`, o executor do Windows, os módulos do topo do tooling e as contagens certas. As linhas que descrevem o renderizador 3D futuro são trocadas pelo stream do renderizador.
- `NativeLibraries.hpp` vai para `engine/include/haylen/platform/native/`, e as fontes de `CollectionDiff` e `CollectionIds` vão para `engine/src/ui/`, ao lado dos cabeçalhos.
- A pasta vazia de Kotlin da biblioteca Android sai, `sdk.schema.json` vira `haylen-sdk.schema.json`, e `samples/cpp/embedding` ganha o seu `README.md`.
- Guardas novas, que passam hoje (P20): licença ao lado de cada fonte, URLs dos repositórios irmãos só onde são descritos, nenhum arquivo privado rastreado, pastas em minúsculas, camadas dos templates sem caminho repetido, `.clang-format` dos templates igual ao da raiz, a engine sem caminho de `samples/` ou `templates/`, apps só com cabeçalhos públicos, nenhum cabeçalho de sistema em código portátil, hashes do CPM, o nlohmann antes do Varn, patches documentados e com chave, nenhuma biblioteca de terceiros nos plugins das amostras, `#define` só para configurar dependências, o quadro do `KANBAN.md` coerente, as strings de Lua e JSON de várias linhas dos testes entre os marcadores do `clang-format` (59 lugares) e a guarda das chamadas `lua_callk`.
- Testes de regra mais fortes: o `NoHistoryTest` pega "renamed to", "is now", "was replaced by" e "the new name", o `WritingTest` lê `/* */`, docstrings, YAML, shell, HTML, CSS, XML e `.pro` e não aceita mais uma continuação falsa, o `CMakeNameTest` lê a linha seguinte e o `OUTPUT_NAME`, o `SystemMacrosTest` pega cabeçalhos de sistema e `__has_include`, o `LuaLayerTest` lê também `engine/include`, o `EngineBoundaryTest` ganha as APIs de localização, câmera, Bluetooth, compartilhamento, seletores e vibração, o `VersionTest` falha numa cópia da versão, o `ToolScriptTest` falha em vez de lançar `IndexError`, e uma guarda falha numa classe de teste do pytest sem o sufixo `Test`.

Achados cobertos: T-022 (sem as linhas do 3D), T-025 (sem o `.clang-tidy`, que o [KB-375](#kb-375) liga), T-027 e S-036 (o `lateUpdate`), a parte do `lateUpdate` de T-019, F-010, F-027 (sem a categoria `varn`, que vai para o [KB-401](#kb-401)), a parte do README de T-024, P20 e a seção "Weak tests" das regras, e as linhas 7, 8, 9, 11 a 14, 22, 24, 26, 44, 64, 66, 86, 92 a 95, 99, 102 a 105, 114, 117, 123, 125, 126, 130 e 137 das regras.

Andamento: as guardas, os fatos e os docs estão no `main` em `fe0a57b40`, com o lote Linux verde (clang, GCC, format e pytest). Faltam o `REVISAO-GERAL.md`, a sua linha em `.git/info/exclude`, o `__pycache__/` da raiz e a pasta vazia `engine/platform/android/haylen/src/main/kotlin/`, que ficam fora do Git na pasta principal e esperam o dono apagar.

#### Acceptance criteria

- [x] O `AGENTS.md` e os docs não citam nada que não existe e listam tudo o que existe nos lugares que descrevem.
- [x] As guardas novas passam, e os testes de regra mais fortes pegam cada forma da violação num teste do próprio checador.
- [ ] O código antigo saiu: o `REVISAO-GERAL.md`, as linhas mortas, o `__pycache__/` e a pasta vazia.
- [x] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [x] Um teste do repositório falha em cada regra guardada por este cartão.

#### Attachments

- None

### KB-361

- **Title:** A árvore de docs tem um bloco de referência dos manifestos e da linha de comando, e cada assunto numa página só
- **Status:** done
- **Type:** task
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-11-30
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)
- **Progress:** Entregue em `0f245da4f` e `b5064defb`, com o bloco de referência, os guias novos e as checagens do `DocsTest` e do `FileNameTest`. O `ModuleReferenceTest` acha a página de um módulo pelo nome com hífens desde `257ea4c75`, e o lote 7 passou com clang, GCC, o sanitizer de endereços, format e pytest.

#### Description

O `haylen.json`, o primeiro arquivo que todo app escreve, não tem uma página: as chaves estão espalhadas pelo `haylen.md`, pelo `distribution.md`, pelo `core/lua.md` e pelo `plugins.md`. O `plugin.json` e o `haylen-sdk.json` estão dentro de guias, e o `commands.md` se diz referência numa tabela de guias. Assuntos se repetem em páginas diferentes (`haylen_add_app`, plugins de C++ da engine, SDKs e plataformas). O guia do renderizador 2D está em `docs/graphics/`, a matemática 3D tem guia e a 2D não, o 2D não tem a página das suas convenções, e os pares de referências 2D e 3D não seguem o mesmo esboço. A página `docs/lua-api/hotReload.md` tem letras maiúsculas no nome, e `haylen.ai`, `haylen.conversation`, `haylen.video`, o armazenamento e as ferramentas de desenvolvimento não têm guia.

Desenho:
- Um bloco `docs/reference/` com `commands.md`, `haylen-json.md`, `plugin-json.md` e `haylen-sdk-json.md`, listado na seção de referência do `docs/README.md`, e os guias passam a apontar para ele.
- O `haylen_add_app` fica só no `embedding.md`, os plugins de C++ da engine só no `architecture.md`, o `build.md` compila a engine e os SDKs, e o `distribution.md` compila e entrega os apps.
- `docs/2d/graphics.md` é o guia do renderizador 2D, com a sua linha no índice do 2D, o `graphics/rendering.md` fica com o que as duas dimensões dividem, e o `docs/3d/graphics.md` é do stream do renderizador. Este cartão entra antes de o stream escrever o guia 3D.
- Um só `docs/core/math.md` com a matemática das duas dimensões, e `docs/2d/coordinates.md` com as convenções do 2D, como o `docs/3d/coordinates.md`.
- Os pares de referências 2D e 3D seguem um só esboço, com a tabela de funções de três colunas e o sufixo da dimensão nos títulos, e o alias de `haylen.procedural2d` é `procedural2d`.
- `docs/lua-api/hotReload.md` vira `hot-reload.md`, e o módulo continua `haylen.hotReload`. O teste de nomes de arquivo recusa letras maiúsculas fora dos nomes que as plataformas impõem.
- Guias novos: `core/ai.md`, `core/conversation.md`, `core/storage.md`, `graphics/video.md` e `tools/developer-tools.md`.
- Nenhum ponto e vírgula junta frases na prosa (35 lugares).
- O `DocsTest` confere que os módulos de `Binding::preload` são as páginas de `docs/lua-api`, que cada página está nos dois índices, que cada pasta de `engine/include/haylen/2d` e `3d` tem o seu guia, que cada guia tem um bloco de código e que cada pasta de bindings tem a sua pasta de testes (a de `platform/native` ganha os seus).

Achados cobertos: T-018, T-019 (sem o `lateUpdate`), T-020 (sem a mudança do `api-policy.md`, que continua em `docs/tools/`), T-021, D-031, D-032, a página de A-016, P17 (regras) e as linhas 29, 30, 63, 124 e 133 a 135 das regras.

#### Acceptance criteria

- [x] O bloco de referência existe, cada chave do `haylen.json`, do `plugin.json` e do `haylen-sdk.json` está numa página só, e os guias apontam para elas.
- [x] Nenhum assunto se repete entre páginas, e cada módulo tem o seu guia.
- [x] O código antigo saiu: as tabelas de chaves dos guias, as cópias de assuntos e a página com maiúsculas.
- [x] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [x] Um teste do repositório falha numa página fora da árvore, num módulo sem página, num nome de arquivo com maiúsculas ou num guia sem exemplo.

#### Attachments

- None

### KB-362

- **Title:** O JavaScript da web em classes, sem nome escrito pelos dois lados, e um splash só
- **Status:** done
- **Type:** refactor
- **Priority:** high
- **Complexity:** 7
- **Finished:** 2026-11-30
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)
- **Progress:** Entregue em `b2b6982fa`. Os scripts da web são classes com a sua entrada, só o `HaylenPage` escreve o `Module.haylen`, o splash vive uma vez só, os módulos web não têm ciclo de imports, e o `ScriptScopeTest` confere tudo isso. As 12 checagens web passaram no Mac em WebGPU e WebGL2, nos modos página e Worker, e no Linux em WebGL2. A perda do WebGPU no Chrome do Linux, que vem de antes, fica no [KB-405](#kb-405).

#### Description

O `haylen-runtime.js` (1202 linhas) e o `haylen-page.js` (2928 linhas) são uma função anônima cada, com uns 300 fechamentos e nenhuma classe, e os dois escrevem 16 nomes iguais em `Module.haylen`, de modo que quem vence depende do modo e da ordem de carga. O armazenamento de conteúdo guarda estado em variáveis do script, o worker é um handler solto e o `loader.js` é uma variável global com um fechamento. As 13 checagens de navegador de `engine/tests/web` copiam o mesmo driver. Os módulos web dos plugins e dos templates têm funções e estado no nível do módulo. O splash existe duas vezes, no `shell.html` e no template do backend, e as variáveis dos dois já divergem.

Desenho:
- Cada script tem classes com o prefixo `Haylen` e uma linha de entrada: o lado da engine (`HaylenRuntime`, `HaylenEngineCalls`, `HaylenEditorHost`), o lado da página (`HaylenPage`, `HaylenPageInput`, `HaylenTextFields`, `HaylenOverlays`, `HaylenPageAudio`, `HaylenWorkerBridge`), `HaylenContentStore`, `HaylenWorker` e `HaylenLoader`.
- Os dois lados conversam por objetos declarados, e cada nome de `Module.haylen` é escrito por um lado só.
- As checagens de navegador usam a classe `DevtoolsSession` de `engine/tests/web/support/devtools-session.mjs`, e cada checagem é uma classe com um `run` estático.
- Cada módulo web de plugin exporta uma classe, e a entrada do contrato de plugins só chama essa classe. O `simulations.js` importa o que divide com o módulo principal.
- O splash vive uma vez na engine, em `engine/platform/web/haylen-splash.css` e `haylen-splash.js` (a classe `HaylenSplash` com `show`, `progress`, `fail` e `hide`), que o SDK instala, o shell do `haylen_add_app` usa e o backend copia. O `loader.css` fica só com as variáveis que um app troca, e o `loader.js` só com o que o backend acrescenta.

Achados cobertos: L-001, L-002 e L-006 (pastas), P-019, P-024, F-028 e a parte de JavaScript da linha 72 das regras.

#### Acceptance criteria

- [x] Todo script de `engine/platform/web`, do template web, dos módulos de plugin e das checagens de navegador tem só classes e a sua entrada.
- [x] Nenhum nome de `Module.haylen` é escrito pelos dois lados, nos dois modos de hospedagem.
- [x] O app de um projeto CMake e o site do backend mostram o mesmo splash, com as mesmas variáveis, nas checagens de carregamento da web.
- [x] O código antigo saiu: as funções anônimas, as variáveis de script, o driver copiado e o segundo splash.
- [x] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [x] Um teste do repositório falha numa declaração de topo de um script fora das entradas que a plataforma impõe.

#### Attachments

- None

### KB-363

- **Title:** Um registro de tipos em C++ e eventos tipados num barramento só
- **Status:** doing
- **Type:** refactor
- **Priority:** high
- **Complexity:** 8
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)
- **Progress:** No `main` de `c4aa0fefb` a `9ec8882cf`: o registro de tipos com o `core::Variant`, os campos opcionais e aninhados, todo evento da engine como tipo registrado no barramento, plugins e cenas que ouvem só a entrada, os sinais do `Engine` removidos, o quadro-negro em variantes e as propriedades registradas que um tween anima pelo nome e que o `debug::TypeInspector` mostra e edita. Os lotes passaram no clang, no GCC, no TSan e no ASan, e o Mac passou nos 3589 testes depois de achar o `Nil` do Objective-C e a alocação do `std::format` da libc++. Falta o C5, que espera o B8 do renderizador 3D.

#### Description

As propriedades de um tipo são descritas quatro ou cinco vezes: nos lambdas de cada trilha de tween, no inspetor (que só o Lua alimenta, então um app C++ não inspeciona nada), no JSON da UI, nos serializadores de nós e no `ClassBuilder` de cada binding. Um mesmo fato chega por três ou quatro caminhos: o sinal `appStateChanged`, os eventos `kAppActive` do `EventBus`, o `Plugin::event` e a fila de eventos das GUIs, com payloads em JSON que alocam e perdem o tipo dentro do C++. O armazenamento salva no evento da plataforma, enquanto o app ouve o evento do barramento.

Desenho:
- `core::TypeRegistry` guarda o descritor de cada tipo: nome, base, propriedades (tipo do valor, leitura e escrita, marcas `serialize`, `animate`, `inspect` e `readOnly`, faixa, unidade e nomes de enum) e métodos para o console. Cada tipo se registra em C++, ao lado da sua classe, por chamadas explícitas, sem macro.
- `core::Variant` é o valor pequeno que o quadro-negro da IA, o inspetor e os componentes de nó dividem. As variáveis das conversas ficam em JSON, porque são documentos que o catálogo de idiomas e os arquivos salvos dividem e que guardam tabelas.
- Os primeiros consumidores são o tween por caminho de propriedade, o `debug::Inspector` com um provedor nativo e os payloads do barramento.
- Dois mecanismos só: sinais pertencem a objetos, e o barramento leva os eventos da engine e do app, cada um um tipo de C++ registrado uma vez com o seu nome e os seus campos. O C++ ouve por tipo, sem JSON, e o JSON existe só na fronteira com o Lua.
- Os sinais do `Engine` saem, o `Plugin::event` recebe só a entrada crua da plataforma, e cada fato do ciclo de vida chega aos plugins como um evento tipado, numa ordem escrita.
- O desenho é feito com o stream dos nós: o serializador e os valores tipados dos componentes do [KB-357](#kb-357) nascem sobre este registro.

Os eventos das GUIs ficam no [KB-395](#kb-395).

Achados cobertos: S-007, S-011 e S-034.

Andamento: o primeiro commit, com o `core::Variant`, o `core::TypeDescriptor`, o `core::TypeBuilder`, o `core::TypeRegistry`, o `Engine::getTypes()` e o módulo `haylen.types`, passou nas checagens do Mac e está no lote Linux. O próximo é o barramento tipado, com os donos sobre o `core::Lifetime` do [KB-364](#kb-364).

#### Acceptance criteria

- [x] Um app C++ inspeciona e anima as propriedades dos seus objetos pelo registro, com testes.
- [x] Cada fato do ciclo de vida tem um só evento tipado, que o app, os plugins e o armazenamento ouvem na mesma ordem.
- [x] Emitir um evento tipado não aloca, conferido pelo `test::AllocationTracker`.
- [ ] O código antigo saiu: os sinais do `Engine`, os eventos do barramento com JSON dentro do C++ e os valores dinâmicos duplicados.
- [x] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [x] Um teste do repositório falha num evento do barramento emitido com JSON dentro do C++.

#### Attachments

- None

### KB-364

- **Title:** Um `core::Lifetime` para tudo que registra, e tarefas com dependências no job system
- **Status:** done
- **Type:** refactor
- **Priority:** high
- **Complexity:** 7
- **Finished:** 2026-11-30
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)
- **Progress:** No `main` de `1bce69d51` a `a5d8e87ca`, com o Varn em `0eb2ba0a4`: o `core::Lifetime` e o `LifetimeSource` em sinais, barramento, ponte, timers, tweens, assets, leituras da GPU, GUIs e nos seis registros de pacotes, comandos, handlers, desenhistas, monitores e efeitos; o grafo de tarefas com `TaskHandle`, `InplaceFunction`, `FunctionRef` e `JobSystem::schedule`; a `core::SerialQueue` no armazenamento; o passo do Box2D por `TaskHandle::wait`; e o `LifetimesTest`. O pool do Varn não aloca por job quando a fila cabe. Os lotes passaram no clang, no GCC, no TSan e no ASan, e o Mac passou nos 3558 testes. O teste completo do Mac achou uma corrida rara entre a espera e o worker que deixa uma tarefa pronta, corrigida com um teste que a provoca. O conserto do C4268 do MSVC, o construtor `constexpr` das operações do `InplaceFunction`, passou no laptop Windows com o MSVC 19.51 e avisos como erros, com os 3587 testes, O conserto entrou no `main` em `2aa641d85`, depois de passar no Linux com o clang e o GCC.

#### Description

O C++ tem cinco jeitos de dizer que algo acabou: ids inteiros, `std::shared_ptr`, `core::Connection`, um alvo `const void*` com uma função de vida nos tweens e sete flags `std::shared_ptr<bool>` feitas à mão. O `JobSystem::run` não tem dono nem cancelamento. O job system não tem handles, dependências nem filas em série, então o armazenamento monta a sua fila com mutex e `std::deque`, a física 3D adapta uma barreira própria, e o `parallelFor` só roda na thread de quadro.

Desenho:
- `core::Lifetime` é um token barato com o estado de fim, que toda API de C++ que registra algo aceita: jobs, retornos de assets, timers, tweens, ouvintes do barramento e de sinais e leituras da GPU. Todo registro devolve uma `core::Connection` que o cancela.
- O `Lifetime` troca as flags de vida, e `lua::Owners` liga o dono do Lua a um `Lifetime`. As vozes do mixer continuam com `VoiceId`, porque são valores do mixer.
- `core::TaskHandle` com dependências (`JobSystem::schedule(work, {after})`, `wait`, `isDone` e o cancelamento pelo `Lifetime`), funções pequenas sem alocação para os jobs quentes, `core::SerialQueue` no pool de I/O e o `parallelFor` chamado de qualquer tarefa. Na web tudo continua em linha.
- O armazenamento usa a `SerialQueue`. O repositório de conteúdo guarda os seus dados com um mutex em volta de gravações síncronas, que os chamadores precisam acabadas, então não é uma fila de trabalho e fica como está. O renderizador 3D, a animação 3D, os nós e a física usam os handles, e o [KB-037](#kb-037) adota o mesmo token.

Achados cobertos: S-009 e S-010.

#### Acceptance criteria

- [x] Toda API de C++ que registra algo aceita um `Lifetime`, e uma conclusão que chega depois do fim do dono não roda, com testes.
- [x] Tarefas com dependências e filas em série funcionam em todas as plataformas, com testes do sanitizer de threads.
- [x] O código antigo saiu: as flags de vida, o alvo `const void*` dos tweens e as filas feitas à mão.
- [x] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [x] Um teste do repositório falha num `std::shared_ptr<bool>` de vida ou numa fila de funções com mutex fora do `core::SerialQueue` e do job system.

#### Attachments

- None

### KB-365

- **Title:** Contrato de plugins v2: serviços por interface, estágios com nome e o app que troca ou tira um plugin embutido
- **Status:** doing
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 9
- **Progress:** O estudo e o desenho do contrato ficaram prontos em 2026-12-07, fora do repositório, com um plano de 12 blocos. O dono escolheu a fronteira em C com a camada C++ gerada de um arquivo que descreve todos os serviços, que também gera os bindings de Lua e de outras linguagens, com o código gerado guardado no repositório como a única exceção à regra. Um núcleo pequeno (carregador, serviços, estágios, tipos, eventos, jobs, relógio, log) oferece tudo como serviço, e todo o resto da engine vira plugin na pasta do seu sistema. Os blocos 3 em diante da GUI esperam os blocos 3 e 4 deste contrato.
- **Dependencies:** [KB-076](#kb-076), pelos commits B1 a B9 da fronteira do renderizador, que criam o `Graphics2DPlugin`; [KB-156](#kb-156) e [KB-157](#kb-157), pelos componentes de nó da animação 3D, que acrescentam o `Animation3DPlugin`.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O registro de plugins acha um plugin pelo `typeid` da classe concreta, numa lista fixa, e os plugins do app rodam depois dos embutidos em toda fase. Plugins e contextos se acham pela classe concreta: a UI pega o `TextPlugin` e o `LocalizationPlugin`, a depuração pega a UI, a navegação e o roteador pegam o `StoragePlugin`, as estatísticas pegam o `NetPlugin` e a física 2D pega a depuração. Os cabeçalhos públicos do `VideoPlugin` e do `TextPlugin` recebem o `platform::Host` interno. Assim nenhum plugin troca a UI, o texto, o armazenamento, o áudio ou a depuração, nenhum tira um embutido e nenhum roda antes de um. Os plugins ficam todos em `plugins/`, longe dos seus subsistemas, o que contradiz a regra das pastas `2d` e `3d`. O `Nodes3DPlugin` e o `Animation3DPlugin` não dizem que algo se move, então um app com `window.redraw` em `onChange` congela um animador 3D.

Desenho:
- Cada plugin tem um descritor: o nome, os serviços que dá (por interface), os serviços de que precisa e o estágio de cada gancho, com `before` e `after`.
- Os estágios têm nome e estão escritos: `input`, `preUpdate`, `fixedUpdate`, `update`, `lateUpdate`, `prepareRender`, `render`, `ui`, `overlay` e `endFrame`, e os ganchos de hoje caem neles.
- Plugins e contextos pegam serviços por interface (`engine.getService<T>()`), como `storage::ResumeStore`, `localization::Catalogs`, `text::FontLibrary` e `debug::Drawings`, e nenhuma classe concreta de plugin aparece fora do seu arquivo e dos seus testes. Os cabeçalhos públicos de plugin não recebem o host interno.
- Os embutidos são o `PluginSet` padrão, e `Application::configurePlugins(PluginSet&)` roda antes de qualquer plugin começar e pode tirar um embutido, trocar quem dá um serviço ou acrescentar plugins em qualquer estágio. Dois que dão o mesmo serviço param a partida com os dois nomes.
- Cada plugin vive com o seu subsistema, na pasta e no namespace dele, como `physics2d::Physics2DPlugin` em `2d/physics/` e `audio::AudioPlugin` em `audio/`, e todo cabeçalho de plugin é público. `plugins/` guarda só a interface e o registro, e o `LiveObjects` vai para `core/`.
- O `Nodes3DPlugin` e o `Animation3DPlugin` respondem `isAnimating` pelos tipos de componente e pelos players que seguem, com um teste de regressão.
- O [KB-357](#kb-357) escreve os plugins dos nós já neste contrato, e a ordem do quadro do [KB-036](#kb-036) é escrita com estes estágios.

Achados cobertos: S-001, S-036 (a lista de ganchos vira a lista de estágios), L-008 (camadas), F-003, D-017 e a linha 74 das regras.

Em 2026-12-07 o dono subiu a meta deste cartão: toda parte da engine, inclusive o núcleo, é um plugin, e o contrato de plugins é desenhado para não mudar mais e ainda assim aceitar qualquer necessidade futura, porque cada mudança obrigaria todo mundo a refazer os seus plugins de C++, de Lua e de outras linguagens, inclusive os binários fechados. O dono esclareceu que não se trata de manter desenhos antigos: a engine não pode chegar à versão final com uma interface de plugin mal pensada para o futuro e que muda o tempo todo, então o contrato tem de nascer completo e certo, cobrindo todo tipo de extensão que a engine e os recursos futuros vão precisar. Por isso o contrato fica enxuto e os recursos novos entram pelos mecanismos que ele já tem: serviços achados por nome e versão, estágios e eventos com nome, propriedades pelo registro de tipos e opções extensíveis, sem layout de classe C++ na fronteira dos binários, e a regra do `AGENTS.md` que manda os plugins seguirem cada mudança de API é trocada pela regra do contrato estável quando o desenho entrar. O desenho parte de um estudo de como os motores e as plataformas de referência mantêm contratos estáveis de extensão por anos.

Em 2026-12-07 o dono perguntou se o contrato aceita um plugin fechado que embrulha um SDK fechado de serviços online com API em C (bibliotecas prontas por plataforma, um tick por quadro, callbacks na thread do tick, pacotes de rede em alto volume e uma inicialização que só roda uma vez por processo). Cabe no desenho, com dois acréscimos: um escopo de processo para serviços e plugins, criado uma vez e mantido entre os motores que o app recria a cada reinício e no desenvolvimento, e contribuições de `plugin.json` que colocam arquivos no produto de Windows, Linux e macOS e nomeiam o executável que o pacote inicia, como o lançador de um anti-cheat.

#### Acceptance criteria

- [ ] Um app troca, tira e acrescenta plugins pelo `configurePlugins`, com um teste que troca um embutido por outro que dá o mesmo serviço.
- [ ] Um plugin roda antes de um embutido num estágio, por `before`, com um teste da ordem.
- [ ] Um app em `onChange` continua desenhando um animador 3D que toca, num teste que falha sem a correção.
- [ ] O código antigo saiu: o `getPlugin` por classe concreta fora do seu arquivo e a pasta de plugins com os subsistemas.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num `getPlugin` de classe concreta fora do arquivo do plugin, num contexto que inclui `plugins/` e num plugin fora da pasta do seu subsistema.

#### Attachments

- None

### KB-366

- **Title:** A camada Lua organizada em `toolkit/`, `runtime/`, `development/` e `debug/`, com um `lua::Module` por módulo e o `haylen.bridge`
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 7
- **Dependencies:** [KB-076](#kb-076), pelo commit do toolkit Lua sem 2D; a varredura de vocabulário do physics3d ([KB-176](#kb-176), [KB-177](#kb-177)), que traz o `lua::ObjectEvents` ao toolkit; [KB-156](#kb-156) e [KB-157](#kb-157), pelos bindings novos da animação 3D.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

`engine/lua/src/runtime/` junta o toolkit público, o runtime dos scripts, as classes `Scripted*` do núcleo e o binding de `haylen.jobs`. `engine/lua/src/debug/` junta os bindings de `haylen.debug` com o depurador e o orçamento de execução, `development/` está no namespace errado e `plugins/` tem só dois plugins. O binding das fontes está em `graphics/` sem uma pasta `text/`. O `CoreModule` instala onze módulos Lua, o `Graphics2DModule` instala o `haylen.graphics` sem dimensão, e 49 módulos Lua têm 31 classes `lua::Module`. O módulo da ponte com o código nativo se chama `haylen.platform`, e o arquivo `LuaPlayer.cpp` repete `Lua` no nome. O traço `Type<T>::name` não segue a regra das constantes.

Desenho:
- `engine/lua/src/toolkit/` tem as implementações de `engine/lua/include/haylen/lua/`, arquivo por arquivo.
- `engine/lua/src/runtime/` fica só com o runtime dos scripts.
- `JobsBinding`, `ScriptedScene`, `ScriptedTransition` e `ScriptedLoadingView` vão para `engine/lua/src/core/`, e o binding das fontes vai para `engine/lua/src/text/`.
- `engine/lua/src/development/`, em `haylen::lua::development`, tem tudo o que só uma sessão de desenvolvimento tem: a recarga de módulos, o depurador, o orçamento de execução, os seus dois plugins e o `Development`. `engine/lua/src/plugins/` sai, e `debug/` fica só com os bindings de `haylen.debug`.
- Um `lua::Module` por módulo Lua, com o nome dele (`WindowModule`, `DisplayModule`, `CollectionsModule`, `TimerModule`, `SceneModule`, `SignalModule`, `EventsModule`, `MathModule`, `TweenModule`, `AiModule`, `LogModule`, `ViewportModule`, `GraphicsModule`, `Lighting2DModule`, `SystemModule`, `AccessibilityModule`, `ImGuiModule` e `PreferencesModule`), e o `CoreBinding` se divide em `CoreBinding`, `LogBinding` e `ViewportBinding`.
- `haylen.platform` vira `haylen.bridge`, com `docs/lua-api/bridge.md`, e o campo `haylen.platform` continua com o nome da plataforma. Os plugins do repositório irmão mudam na mesma janela. Os docs e os templates registram só pelo `haylen.log`.
- `LuaPlayer.cpp` vira `engine/lua/src/player/ApplicationFactory.cpp`.
- O traço `Type<T>::name` vira `kName`.

Achados cobertos: F-004, F-011, F-012 (com a pasta `development/`), F-013, F-022, A-002, A-015, A-017, a parte do `kName` de D-001 e a linha 75 das regras.

#### Acceptance criteria

- [ ] Cada pasta da camada Lua tem um papel só e o namespace dela, e as fontes do toolkit espelham os cabeçalhos.
- [ ] Cada módulo Lua tem exatamente um `lua::Module`, e o `haylen.bridge` funciona em todas as plataformas com os plugins do repositório irmão.
- [ ] O código antigo saiu: as pastas misturadas, o `CoreModule` de onze módulos, o `haylen.platform` como ponte e o `LuaPlayer.cpp`.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num módulo Lua com zero ou dois `lua::Module`, num arquivo da camada Lua fora do namespace da sua pasta e num `Type<T>::name`.

#### Attachments

- None

### KB-367

- **Title:** Os contextos do 2D em camadas, sem ciclos, como os do 3D
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 7
- **Dependencies:** [KB-076](#kb-076), pelos commits B1 a B9, que trazem o `debug::DebugDraw`. O commit dos componentes 2D do [KB-357](#kb-357) espera este cartão.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

Os contextos do 2D dependem uns dos outros em ciclos: `graphics2d` inclui `lighting2d`, que inclui `physics2d` e `tiled`, que incluem `graphics2d`, e `physics2d` inclui `procedural2d`, que inclui `tiled`, que inclui `physics2d`. `spatial2d` depende do `graphics2d` pelo `ScreenPicker`, e `particles2d` depende da física e das luzes. O 3D forma um grafo limpo. Os ciclos impedem um plugin de trocar um subsistema 2D. O `tiled` lê o formato e também faz corpos e desenha. A câmera 2D segue alvos sozinha, ao lado de um `CameraRig` que também move a câmera. Os shaders da engine são uma pasta plana de programas do 2D.

Desenho:
- Uma só ordem de camadas para as duas dimensões: `math`, `spatial` e os leitores de formato (`gltf`, `tiled`) embaixo, `graphics` com as luzes como dados de desenho, a simulação (`physics`, `navigation`, `particles`, `animation`) acima de `spatial`, e os componentes de nós e os adaptadores que juntam dois contextos em cima.
- `lighting2d::Light2D` são dados que o renderizador lê, e os oclusores feitos de corpos vão para `physics2d::BodyOccluders2D`, sem a Box2D fora da física.
- O desenho de depuração da física passa pelo `debug::DebugDraw`.
- O `tiled` só lê: `physics2d::TileCollision2D` faz os corpos de um mapa e `graphics2d::TileMapRenderer2D` o desenha. O autotile trabalha sobre uma grade de `procedural2d`, e a ponte com o mapa fica num adaptador em cima. A fratura usa um Voronoi de `math` ou de `spatial2d`.
- A câmera dá o raio, com `Camera2D::screenRay(point)`, e as estruturas e os mundos recebem o raio ou o ponto. O `ScreenPicker` e as formas `pick(camera, …)` saem.
- `CameraRig2D` com os tipos `follow`, `zones` e `rail`, feito por `graphics2d.newCameraRig(kind, camera, options)`, e o seguir da câmera vai para o rig `follow`. O [KB-079](#kb-079) usa o mesmo nome no 3D, `CameraRig3D`.
- Os programas do 2D vão para `engine/shaders/2d/`, os do 3D para `engine/shaders/3d/` e os que todo renderizador divide ficam em `engine/shaders/`.

Achados cobertos: D-003, D-026, a parte de código de D-027, a parte 2D de D-028 e F-023.

#### Acceptance criteria

- [ ] Os contextos do 2D formam um grafo sem ciclos, na mesma ordem de camadas do 3D.
- [ ] As capturas das categorias de física, luzes, Tiled, partículas e câmera ficam iguais antes e depois.
- [ ] O código antigo saiu: o `ScreenPicker`, as formas `pick(camera, …)`, o seguir dentro da câmera e os corpos e desenhos dentro do `tiled`.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente, com a regra de que o 2D e o 3D têm as mesmas camadas.
- [ ] Um teste do repositório falha numa inclusão entre contextos de uma dimensão fora da ordem de camadas.

#### Attachments

- None

### KB-368

- **Title:** As ajudas que se repetem ficam num lugar só: FNV-1a, UTF-8, UTF-16 e a leitura de JSON
- **Status:** todo
- **Type:** refactor
- **Priority:** medium
- **Complexity:** 5
- **Dependencies:** a varredura de vocabulário do physics3d ([KB-176](#kb-176), [KB-177](#kb-177)), que mexe no `StateHasher`. Os serializadores do [KB-357](#kb-357) usam o leitor de JSON deste cartão.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O FNV-1a está escrito sete vezes, a conversão de UTF-8 para UTF-16 duas vezes (na plataforma do Windows e nos dispositivos do Direct3D), e um `toValidUtf8` vive em `platform::TextHelper`, ao lado do `core::Utf8`. Cada parser lê os valores de JSON à mão, com 107 `readNumber`, 21 `readColor` e 25 `requireObject`, e com mensagens diferentes para o mesmo erro.

Desenho:
- `core::Fnv1a`, privado e `constexpr`, com `mix` de um inteiro e de bytes, usado pelos sete lugares. O formato do `SaveSlots` no disco fica igual. Este cartão leva o [KB-338](#kb-338) aos sete lugares.
- Uma classe de texto do Windows que a plataforma e os dispositivos do Direct3D usam, em `engine/src/core/windows/WideText.cpp`, escolhida pelo `HAYLEN_SYSTEM_API`.
- `core::Utf8::toValid` troca o `platform::TextHelper`.
- `core::JsonReader` leva o arquivo e o caminho da chave e lê número, inteiro, booleano, texto, cor, `vec2`, `vec3`, objeto e lista, com uma frase por tipo e a linha e a coluna do `core::JsonValidator`. Ele serve o tema, o estilo, a configuração do app, a posição da janela, os efeitos de partículas, os esqueletos e o Tiled, e os nós do [KB-357](#kb-357).

Achados cobertos: F-015 (com o [KB-338](#kb-338)), F-016, F-017 (sem os serializadores de nós, que o [KB-357](#kb-357) escreve sobre o leitor), P-026 e a parte de UTF-8 de L-028 (camadas).

#### Acceptance criteria

- [ ] Um FNV-1a, uma conversão de UTF-16 e uma validação de UTF-8 na engine, com testes dos valores conhecidos.
- [ ] Todo parser de JSON da engine usa o `core::JsonReader`, e cada erro diz o arquivo, a chave, a linha e a coluna.
- [ ] O código antigo saiu: as sete cópias, o `TextHelper` e os `read*` privados dos parsers.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha numa constante do FNV-1a fora do `core::Fnv1a`, num `MultiByteToWideChar` fora do `WideText` e num `readColor`, `readNumber` ou `requireObject` fora do `core::JsonReader`.

#### Attachments

- None

### KB-369

- **Title:** Toda entrada vinda de outra linguagem passa por um só guarda de erros
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-12-02
- **Progress:** A execução completa 46791892416 no `main` (`9571e2506`) passou em todos os jobs, e o Mac da nuvem passou os sanitizers de endereço (3643) e de threads (3644) no `main` `43bd0bb4c` sem relatório.
- **Dependencies:** o stream do iOS ([KB-341](#kb-341), [KB-349](#kb-349)), que mexe nas entradas da Apple.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

Uma exceção de C++ que sai de uma função JNI ou de um bloco de Objective-C encerra o processo sem relatório, enquanto a mesma falha na web vira um erro da engine. A web passa por `WebEntry::guard` e a interface C por `NativeApi::guard`, mas as 50 exportações de JNI e as entradas do UIKit, do AppKit e da ponte de Objective-C não passam por guarda nenhum. Algumas entradas também fazem trabalho em vez de só chamar uma classe, como o `nativeCutouts` do Android e o bloco `extern "C"` de `WebOutputs.cpp`, e o teste de escopo aceita qualquer corpo dentro de `extern "C"`.

Desenho:
- `platform::BoundaryGuard`, que junta o `WebEntry` e o `NativeApi::guard`, é o único guarda de toda entrada: as exportações de JNI, as entradas de Objective-C no C++, as exportações da página e a interface C.
- O corpo de uma entrada de linkagem C é uma chamada só, pelo guarda, e a lógica de `nativeCutouts` e de `WebOutputs.cpp` vai para as suas classes.
- As funções `Java_*` e o `RegisterNatives` ficam só em `AndroidJniExports.cpp`, e as chamadas `->Call*Method` e `->NewObject` só em `JavaBridge.cpp`.

Achados cobertos: P-016, P-017, a parte de `extern "C"` de L-027 (camadas), P18 (regras) e as linhas 41 e 43 das regras.

#### Acceptance criteria

- [x] Uma exceção lançada dentro de uma entrada de JNI, de Objective-C, da página e da interface C vira um erro da engine com relatório, num teste de cada caminho.
- [x] Toda entrada de linkagem C só chama a sua classe pelo guarda.
- [x] O código antigo saiu: o `WebEntry`, o `NativeApi::guard` e a lógica dentro das entradas.
- [x] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [x] Um teste do repositório falha numa entrada exportada cujo corpo não passa pelo guarda ou faz mais que uma chamada.

#### Attachments

- None

### KB-370

- **Title:** O contrato de plugins com as mesmas palavras em toda linguagem, e o código nativo do app como um plugin local
- **Status:** todo
- **Type:** refactor
- **Priority:** medium
- **Complexity:** 6
- **Dependencies:** o stream do iOS ([KB-341](#kb-341), [KB-349](#kb-349)).
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O autor de um plugin aprende três vocabulários para um contrato só: `removeHandler:` e `unregister`, `loadWithContext:`, `onLoad` e `load`, `appDidFailWithError:` e `onAppError`, `HaylenOverlayItem` e `HaylenOverlay.Panel`, `openVideoStream` e `videoStream`. O código nativo do app tem um segundo mecanismo ao lado dos plugins: um `+load` de Objective-C que contorna a linguagem, o registro na classe de aplicação do Android e um script da web que escreve no `Module.preRun`. Cada plugin de desktop define a sua macro de exportação. O `HaylenPlugin.h` declara cinco classes e o `HaylenRequirements.h` duas, e o `HaylenBridgeAsync.swift` junta um tipo e três extensões. A biblioteca Android `dev.haylen:haylen-plugins` tem um nome que não diz que é a API dos plugins.

Desenho:
- Uma tabela do vocabulário do contrato em `docs/platform/plugins.md`, e cada linguagem usa essas palavras na sua grafia.
- O código nativo do app é um plugin local de id `app`, com o mesmo contrato de todo plugin em toda plataforma. O `AppBridgeLoader.m`, o registro na classe de aplicação e o uso da ponte pelos `scripts` de `platforms.web` saem.
- O `HaylenNative.h` dá a macro `HAYLEN_NATIVE_EXPORT`.
- Um cabeçalho por classe: `HaylenPlacement.h`, `HaylenOverlay.h`, `HaylenOverlayItem.h`, `HaylenPluginContext.h`, `HaylenRequirement.h` e `HaylenPlugin.h` com o protocolo, que importa os outros. No Swift, `HaylenFailure.swift` e as extensões em `Tipo+Assunto.swift`.
- A biblioteca vira `dev.haylen:haylen-plugin-api`, nos módulos Gradle, nos templates, nos docs e nos plugins do repositório irmão, na mesma janela.

Achados cobertos: P-020, P-021, P-022, P-031, a parte da Apple e do Swift de F-014 e a parte do `HaylenBridgeAsync.swift` de L-005 (pastas).

#### Acceptance criteria

- [ ] O contrato usa as mesmas palavras em Objective-C, Swift, Java, Kotlin e JavaScript, e o template de plugin e o plugin de demonstração rodam em toda plataforma.
- [ ] O código nativo de um app novo é um plugin local e responde o seu método e o seu evento em toda plataforma.
- [ ] O código antigo saiu: o `+load`, o registro na classe de aplicação, as macros copiadas, os cabeçalhos de várias classes e o nome `haylen-plugins`.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório compara os nomes públicos do contrato nas três plataformas e falha num nome fora da tabela.

#### Attachments

- None

### KB-371

- **Title:** O tooling em camadas: um executor de processos, um relógio, um leitor de ELF, backends com o mesmo desenho e testes que espelham o pacote
- **Status:** todo
- **Type:** refactor
- **Priority:** medium
- **Complexity:** 8
- **Dependencies:** [KB-345](#kb-345) e [KB-347](#kb-347), que mexem no backend do desktop, nas ferramentas do LLVM e nas árvores de CMake.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

Uns 25 lugares chamam o `subprocess` direto, sem o log do comando nem o erro tipado, e o `time.sleep` aparece em dez módulos, ao lado do `clock.py` que existe para os testes moverem o tempo. Há três jeitos de ler um ELF. As ferramentas fixadas moram em dois lugares, e `toolchains/` importa um backend. `terminal.py`, `process.py` e `clock.py` ficam no topo do pacote, sem camada. `assets/` tem um módulo só, e `native/` junta árvores de CMake, bibliotecas nativas e um leitor de ELF. Os backends têm desenhos diferentes para as mesmas peças (o port, o que o backend e o port dividem, as contribuições, a verificação, o lançamento e o template). Os testes não espelham o pacote, e nomes quase se repetem (`protected_release.py` e `protected_releases.py`, dois `app_run.py`).

Desenho:
- `core/terminal.py`, `core/process.py` e `core/clock.py`. O `Process` ganha um limite de tempo no `capture` e no `attempt` e um `spawn` para filhos longos, e todo módulo passa pelo `ToolingContext.process` e pelo `ToolingContext.clock`.
- `toolchains/` guarda só as ferramentas que vários alvos dividem, e as do Android, da Apple e do Emscripten vão para as pastas dos seus backends.
- Um `ElfFile` sobre o pyelftools em `platforms/elf_file.py`, ao lado do `symbol_resolution.py`. O `ElfLibrary` e a chamada do `llvm-readelf` saem.
- `assets/` vira `shaders/`, as árvores de CMake e as duas árvores da engine vão para `cmake/`, e `native/` fica só com as bibliotecas nativas.
- Um desenho por backend: `<nome>_backend.py`, `<nome>_port.py` com a classe `<Nome>Port` (como `ApplePort`), `<nome>_platform.py`, `<nome>_contributions.py`, `<nome>_project.py` com `TEMPLATE`, `<nome>_verifier.py`, `<nome>_launcher.py` onde o backend roda apps, e cada formato de pacote no seu módulo.
- Nomes pelo que guardam, como `ReleaseBuilder` e `LaunchedApp`.
- `tools/tests/<pacote>/test_<módulo>.py` para cada pacote, com os testes de regra em `repository/`.

Achados cobertos: T-003, T-004, T-005, T-006, T-007, T-008, T-009, T-010 e T-026.

#### Acceptance criteria

- [ ] Nenhum módulo chama o `subprocess` ou o `time.sleep` fora do `Process` e do `Clock`, e cada espera tem limite.
- [ ] Os quatro backends seguem o mesmo desenho, descrito no `build.md`.
- [ ] Cada módulo do pacote tem o seu teste na pasta espelhada.
- [ ] O código antigo saiu: os leitores de ELF extras, os módulos sem camada e os nomes repetidos.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num `import subprocess` ou `time.sleep` fora do seu módulo, numa camada que importa um backend, num backend fora do desenho e num teste fora da pasta do seu pacote.

#### Attachments

- None

### KB-372

- **Title:** Os dispositivos de GPU dividem as regras do contrato e as peças que não dependem da API
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 8
- **Dependencies:** [KB-356](#kb-356), pela leitura do OpenGL; [KB-350](#kb-350), pela leitura de volumes; [KB-355](#kb-355), pelo CMake dos testes.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

Cada dispositivo de GPU reescreve a máquina de estados do contrato, com nomes diferentes para o mesmo estado, e o dispositivo nulo confere regras mais duras que os dispositivos que vão para os apps, sem a `HandleTable` e sem a checagem de geração. As leituras, a destruição adiada por quadro, a memória de envio e a captura pelo RenderDoc estão escritas de novo em quatro a seis dispositivos, com falhas que mudam de um para outro. O que acontece depois de um dispositivo perdido varia por API. O conjunto de dispositivos é uma lista fechada de `#if`, o nome da API tem três buscas com um retorno silencioso, e o Vulkan inclui um cabeçalho da plataforma. As peças iguais têm nomes diferentes em cada pasta.

Desenho:
- `gpu::FrameRules` acompanha o quadro, o pass, o pipeline, os bindings, os blocos de uniforms, as leituras fora de passes, a ordem das capturas e os grupos de depuração, e todo dispositivo o chama em cada entrada. O `NullDevice` é o `FrameRules` mais a gravação, sobre a `HandleTable`.
- `gpu::MappedReadback` faz o `poll` uma vez sobre um objeto de staging de cada API, com `PixelConverter::convertImage`, e a falha tem uma frase só.
- `gpu::RetireQueue<Entry>` e `gpu::FrameArena`, com a parte de cada API pequena.
- `renderdoc::Capturer` com `getSupport`, `begin` e `end`, e o PIX como primeira escolha no Direct3D 12.
- Depois de uma perda, toda criação devolve um handle inerte e todo quadro não desenha nada, sem exceção na thread de quadro, e o dispositivo nulo simula uma perda.
- `gpu::DeviceRegistry`, onde cada pasta de dispositivo registra a sua fábrica, e o dispositivo de um port também, então um plugin acrescenta ou embrulha um dispositivo. O `EnumNames` de `gpu::Device::Api` é a única busca, sem retorno silencioso.
- A constante do Vulkan vai para `gpu::Surface::kHeldPresentSeconds`.
- Um nome por papel em toda pasta: `Conversions`, `GpuTimer`, `RetireQueue`, `UploadRing`, `BufferReadback`, `ImageReadback`, `Staging` e `Capturer`, e `kLegacyTextureBindings` vira `kApple2TextureBindings`.

Achados cobertos: L-009, L-010, L-011, L-012, L-013, L-014, L-015, L-016 e L-029 (camadas), F-018 e a linha 40 das regras.

#### Acceptance criteria

- [ ] Todo dispositivo e o dispositivo nulo seguem as mesmas regras do contrato, e os testes de conformidade de GPU passam em toda API.
- [ ] Uma perda de dispositivo tem o mesmo comportamento em toda API, num teste do dispositivo nulo e nos testes de GPU.
- [ ] Um plugin registra um dispositivo pelo registro, com um teste.
- [ ] O código antigo saiu: as máquinas de estado copiadas, as leituras, filas, anéis e capturas repetidos e os nomes diferentes.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num fonte de GPU que inclui `platform/`, num nome de API fora da tabela e num `ContractError` lançado fora do `FrameRules`.

#### Attachments

- None

### KB-373

- **Title:** Uma tabela de nomes por enum, `core::EnumTable`, com o `EnumNames` ao lado de cada enum no núcleo
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 6
- **Dependencies:** [KB-076](#kb-076), pelo commit do toolkit Lua sem 2D; a varredura de vocabulário do physics3d ([KB-176](#kb-176), [KB-177](#kb-177)); [KB-156](#kb-156) e [KB-157](#kb-157). O [KB-348](#kb-348) mexe nos mesmos cabeçalhos.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

Os nomes de enum têm três mecanismos: 140 pares estáticos `xFromName` e `xName` no núcleo, 26 especializações de `core::EnumNames` no núcleo e 62 na camada Lua, cada uma repetindo o mesmo laço de busca, mais o `ParticleEnum` e o `physics3d::Joint::fromName`. Algumas tabelas existem só na camada Lua, então um app C++ ou um arquivo de dados não as usa, e alguns nomes não são enum, como o espaço de cor de um tween, o lado de um analógico, os tipos de efeito de áudio, os efeitos de imagem e os conteúdos dos nós 2D. O `AppConfig` repete a busca do nome da API gráfica.

Desenho:
- `core::EnumTable`, com `fromName` e `name` sobre um vetor `constexpr` de pares, é a base de toda especialização.
- Cada enum tem o seu `core::EnumNames` no cabeçalho do núcleo do enum, e toda binding e todo parser de arquivo o usam.
- Os pares `xFromName` e `xName`, as especializações da camada Lua e os mecanismos paralelos saem.
- Todo texto que escolhe um valor é um enum com a sua tabela: `audio::Effect::Kind`, `graphics::ImageEffect::Kind`, `input::GamepadStick`, `core::TweenValue::ColorSpace` e os tipos de conteúdo do 2D.
- As tabelas de formatos de arquivo de fora, como as ordens de desenho do Tiled e os tipos de acessor do glTF, são uma classe própria, porque não são enums da API.

Achados cobertos: A-008, L-024 (camadas), a parte da busca do nome da API de L-015, P3 (regras) e as linhas 58, 73 e 82 das regras.

#### Acceptance criteria

- [ ] Todo enum da API tem um só `core::EnumNames` no núcleo, e nenhuma busca por nome é escrita fora do `core::EnumTable`.
- [ ] Todo nome que o Lua recebe é o valor do enum com a primeira letra minúscula.
- [ ] O código antigo saiu: os pares estáticos, as especializações da camada Lua, o `ParticleEnum` e as buscas à mão.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha numa tabela de nomes fora de um `EnumNames`, numa especialização fora de `engine/include` e `engine/src` e num nome que não segue o valor do enum.

#### Attachments

- None

### KB-374

- **Title:** A física 2D com o vocabulário, o modelo de formas e os pontos de extensão da física 3D, e o `Character2D`
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 9
- **Dependencies:** a varredura de vocabulário do physics3d ([KB-173](#kb-173), [KB-176](#kb-176), [KB-177](#kb-177)), que fixa as palavras; [KB-367](#kb-367), pelas camadas do 2D; [KB-373](#kb-373), pelas tabelas de enum. O commit dos componentes 2D do [KB-357](#kb-357) espera este cartão, porque o componente de corpo nasce no modelo novo.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

A física 2D usa as palavras da Box2D e a 3D as da Haylen: contatos com `x`, `normalX` e `separation`, impactos com `shape` e `x`, filtros de 64 bits nas formas, juntas `revolute`, `prismatic`, `weld` e `mouse` com `bodyA` e `anchorA`, corpos com `velocity`, `lockX` e `bullet`, e o personagem cinemático se chama `Mover`. Uma forma 2D é uma fixture do corpo, com material e eventos próprios, enquanto a 3D é um valor que vários corpos dividem. Os eventos de contato são propriedades de callback sem dono. As consultas alocam a cada chamada, e os raios moram numa classe `Raycaster` à parte. O 2D não tem backend trocável, ouvinte de contatos em C++, categorias com nome nem seção no `haylen.json`. O dono de um mundo 2D só termina o seu desenho de depuração, e o mundo continua andando. As chamadas Lua recebem números soltos em vez de vetores, raios e círculos.

Desenho:
- O vocabulário da física 3D: `ContactEvent2D {first, second, normal, speed, points}`, `ContactPoint2D {point, separation, normalImpulse, tangentImpulse}`, `RaycastHit2D` sobre `math::RayHit2D {point, normal, distance, fraction}` com o corpo e a forma, `QueryFilter2D {mask, sensors, ignore, accept}`, categorias de 32 bits e os mesmos acessores de eventos e de corpos que acordam e dormem.
- Os eventos chegam por `world:on('contactBegin', fn, {owner})` e os outros do 3D, pelo `lua::ObjectEvents`, e as propriedades de callback saem.
- Formas como valores: `physics2d.newBox`, `newCircle`, `newCapsule`, `newPolygon`, `newChain` e `newCompound` fazem formas imutáveis, um corpo tem uma forma ou um composto, o material, o filtro e o sensor ficam no corpo e em cada filho de um composto, e as plataformas de um lado e as esteiras são opções de um filho. Os eventos dizem o filho.
- Pontos de extensão: `Backend2D` com `BackendRegistry2D` e a Box2D embutida, escolhidos pelo `Physics2DPlugin`, `ContactListener2D`, `CollisionCategories2D` de `physics2d.categories` e uma seção `physics2d` do `haylen.json` com os padrões do mundo, no esquema.
- As palavras das juntas, dos corpos e dos mundos do 3D, a junta `target` no lugar da `mouse`, juntas presas ao mundo, `getKey` e os ids de corpos destruídos em 64 bits e `computeStateHash()` do mundo inteiro.
- Consultas que enchem a memória de quem chama em C++ e uma tabela `results` opcional em Lua. Os raios vão para o mundo (`raycast`, `raycastAny`, `raycastAll`, `castShape`, `overlapShape`, `queryPoint`, `queryCircle`, `queryRect`, `raycastBatch` e `raycastBatchAsync`), e os leques, ricochetes e linhas de visão são ajudas sobre eles.
- `Character2D` no lugar do `Mover`, criado como o personagem 3D, com as mesmas palavras (`move`, `ground()`, `update`, `slopeLimit`, `stepHeight`, `onGround`), e o `dropThrough` só no 2D. As partes de um mundo nascem com `world:addX`.
- `PhysicsWorldSettings2D` num arquivo próprio, `Stats` e `Transform` aninhados, `Physics2DPlugin::createWorld` com o dono que termina o mundo, e o `track` sai.
- O Lua recebe valores de `math`: `body:applyForce(force, point, options)`, `world:raycast(ray, filter)` e `world:queryCircle(circle, filter)`, com números só como propriedades ao lado das de vetor. `first` e `second` nos dois lados de uma junta e de um contato.
- A regra do `AGENTS.md` fala das físicas das duas dimensões, e os problemas comuns ficam no `docs/2d/physics.md` e, pelo [KB-182](#kb-182), no `docs/3d/physics.md`.

Achados cobertos: o lado 2D de D-008, D-009, D-010, D-011, D-012, D-013 e D-014, D-022, a parte dos mundos de D-023, D-029, D-034, a parte da física 2D de D-007 e as partes da física 2D de A-005 e A-006.

#### Acceptance criteria

- [ ] A física 2D e a 3D usam as mesmas palavras em C++ e em Lua, conferidas por um teste que compara as duas referências.
- [ ] Um plugin troca o backend da física 2D e ouve contatos em C++, com testes.
- [ ] Os testes da categoria PHY e o benchmark da física 2D passam sem perder desempenho e sem alocar por quadro nas consultas.
- [ ] O código antigo saiu: as fixtures, o `Mover`, o `Raycaster`, as propriedades de callback, o `track` e as formas com números soltos.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num campo, junta ou evento da física 2D fora do vocabulário comum.

#### Attachments

- None

### KB-375

- **Title:** Nada silenciado, nenhuma mensagem fora do padrão e o clang-tidy ligado, em todo canal e em toda linguagem
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 8
- **Dependencies:** [KB-366](#kb-366), que move os arquivos da camada Lua e troca o `Type<T>::name` por `kName`; [KB-355](#kb-355) e [KB-356](#kb-356); o stream do iOS ([KB-341](#kb-341), [KB-349](#kb-349)).
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O código da engine cala avisos com 35 `[[maybe_unused]]` e 13 casts `(void)`, e o Java da engine com 10 `@SuppressWarnings("deprecation")`, nenhum na tabela de dependências do `build.md`. O `EngineMessagesTest` só lê `throw`, `luaL_error` e quatro chamadas do `Log` com texto literal: deixa passar o `luaL_argerror`, as rejeições de promises, as mensagens montadas com `std::format`, os outros `Log`, o Java, o Kotlin, o JavaScript e o Swift da engine, os nomes qualificados como `port::Services` e as frases quebradas. Umas 20 mensagens reais estão fora do padrão, como as do `ModuleGraph.cpp` e do `Warnings.cpp`. As bindings lançam erros de dois jeitos, 249 `luaL_error` e 170 exceções. O `.clang-tidy` existe, mas nada o roda, e o seu filtro de cabeçalhos não acha nenhum arquivo, então as regras de nomes, de `else` depois de `return` e de ponteiros donos não têm checagem.

Desenho:
- Um parâmetro sem uso fica sem nome, e nenhum `[[maybe_unused]]` ou cast `(void)` cala um aviso. O Java usa a API de cada nível com a checagem de versão, sem calar a depreciação.
- Nenhuma marca que cala um aviso ou um lint fica fora da tabela de dependências do `build.md`.
- Uma entrada de binding confere os tipos do Lua com `luaL_check*` e `luaL_argerror`, e toda outra falha lança uma exceção com a frase inteira, que o `Binding::guarded` levanta. Nenhuma binding monta uma frase para o `luaL_error`.
- O `EngineMessagesTest` lê todos os canais e todas as linguagens da engine e junta as partes de uma chamada antes de conferir a frase. As mensagens montadas por partes passam por uma ajuda que recebe a chave.
- O `MessagePathsTest` pega nomes de classe nas mensagens do tooling.
- O clang-tidy roda num job do Linux da matriz completa e pelo `haylen engine tidy`, com o filtro de cabeçalhos certo, os avisos como erros e as regras `readability-identifier-naming`, `readability-else-after-return`, `cppcoreguidelines-owning-memory`, `modernize-use-nullptr` e `cppcoreguidelines-avoid-c-arrays`. Os getters booleanos com `get` viram `is`, `has` ou `can`.

O `shellcheck disable=SC2086` de `.github/actions/caches/caches.sh` também sai, com a lista de argumentos num array.

O aviso `-Wmissing-designated-field-initializers` entra nos avisos da engine em todo compilador que o tem, e os inicializadores do `engine/src/gpu/metal/Device.mm` que deixam o campo `views` de fora dão todos os campos.

Achados cobertos: P5, P11 e P12 (regras), A-022, a parte do `.clang-tidy` de T-025, as linhas 1, 2, 3 (a parte que não é Python), 15, 32, 48 a 51, 85, 116, 127 e 128 das regras e as partes do `EngineMessagesTest` e do `MessagePathsTest` de "Weak tests".

#### Acceptance criteria

- [ ] Nenhum aviso da engine é calado, em nenhuma linguagem, e os builds passam com os avisos como erros em toda plataforma.
- [ ] Toda mensagem da engine e do tooling é uma frase completa, sem nomes internos, em todo canal.
- [ ] O clang-tidy passa sem aviso no código da engine e da camada Lua.
- [ ] O código antigo saiu: os atributos e casts que calam avisos, as anotações do Java, os `luaL_error` com frases e o `.clang-tidy` morto.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha numa marca que cala um aviso fora da tabela e numa mensagem fora do padrão, e o job do clang-tidy falha num nome fora das regras.

#### Attachments

- None

### KB-376

- **Title:** Um contrato de host só: as plataformas da engine usam o `port::Host` e o `port::Player`, como um port
- **Status:** todo
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 9
- **Dependencies:** [KB-369](#kb-369), pelo guarda das entradas; o stream do iOS ([KB-341](#kb-341), [KB-349](#kb-349)), que mexe no `sdl/Host.cpp` e no `sdl/Runtime.cpp`.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

As camadas de plataforma da engine (SDL, worker e Android) derivam do `platform::NativeHost` interno, enquanto um port usa o `port::Host` público, menor, por um adaptador. Assim um port não tem saídas, ganchos do ciclo de vida do player, a parada do depurador, a janela que fica depois de uma falha, a tela cheia noutra tela nem a lista de telas. O `port::BridgeReplies` não tem nenhum chamador, e o `DeviceRecovery` e o `GraphicsApiFallback` são internos, então cada port escreve os seus. A recuperação do dispositivo está escrita três vezes, o Android tem um segundo fallback de APIs gráficas, e o `port::Player` só repassa chamadas. A partida do processo muda de ordem por plataforma, os pontos de entrada do Windows e do Linux moram na pasta do SDL, e um port nunca instala os crash handlers, então um app de port pede relatórios de crash e nenhum é escrito. Os crash handlers de cada sistema estão em dois arquivos, e o da web é vazio.

Desenho:
- O `port::Host` é o único contrato de janela e ganha cada gancho que uma plataforma usa. `sdl::Host`, `worker::Host` e o host do Android o implementam como um port, e o headless também, pelo [KB-388](#kb-388).
- O `NativeHost` vira o único adaptador interno do player, com o nome do que é, como `platform::PlayerHost`, e o `PortHost` sai.
- Toda plataforma começa por `port::Player::installServices` e `port::Player::create`, e o `platform::Player` é a implementação do `port::Player`, sem repasse.
- `platform::GraphicsStartup` tenta a ordem das APIs, guarda as falhas e as perdas e dá o único dispositivo de troca, usado por toda plataforma e oferecido aos ports, e o `AndroidGraphicsApis` cai nele. `Player::recoverLostDevice()` é dono do `DeviceRecovery`.
- `platform::Process` é a partida única: a checagem do processador, os crash handlers, os serviços e a camada de plataforma. Cada pasta de plataforma tem o seu arquivo de entrada (`apple/AppleMain.mm` com `haylen_main` e `main`, `windows/WindowsMain.cpp`, `linux/LinuxMain.cpp`, `web/WebMain.cpp` e `android/AndroidJniExports.cpp`).
- `port::CrashService` é uma capacidade que os runtimes POSIX e Windows registram e o `port::Player::installServices` instala também num port, e os `platform::Services` respondem uma vez onde ela falta. Um `CrashHandlers.cpp` por pasta de sistema, sem o repasse, e o arquivo vazio da web sai.
- O comentário do `Host` lista os hosts como são.

Achados cobertos: P-001, L-001 (camadas), L-017, L-030, P-006, P-007, L-025, F-009, a parte dos crash handlers de P-015 e a parte do comentário do `Host` de P-029.

#### Acceptance criteria

- [ ] Toda plataforma da engine e o port de teste passam pelo mesmo `port::Host` e pelo mesmo `port::Player`, e um port mostra saídas e escreve relatórios de crash, com testes no port de teste.
- [ ] Toda plataforma começa na mesma ordem, a partir do seu arquivo de entrada.
- [ ] O código antigo saiu: o `PortHost`, os repasses do `port::Player`, o segundo fallback do Android, as recuperações copiadas e os crash handlers vazios ou em dois arquivos.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha numa classe de uma pasta de plataforma que deriva do `NativeHost` ou do `platform::Host`.

#### Attachments

- None

### KB-377

- **Title:** A linha de comando com `engine test`, `app test` e `app check` como capacidades dos backends, e a CI com todo passo nomeado
- **Status:** todo
- **Type:** refactor
- **Priority:** medium
- **Complexity:** 7
- **Dependencies:** [KB-371](#kb-371), pelo tooling em camadas; [KB-361](#kb-361), pela página de referência dos comandos; [KB-345](#kb-345), que muda os jobs do Linux; [KB-349](#kb-349), que muda os testes de UI do iOS na CI.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O `haylen test` é um comando com nove modos exclusivos, escolhidos por flags, cujas opções mudam de sentido em cada modo, e ele mistura o desenvolvimento da engine com as checagens dos apps. Os testes de UI e as checagens de partida dos apps são código de plataforma dentro de `tools/haylen/engine/`, importando backends concretos, então um port ou um backend de fora não traz os seus. A pasta do app é posicional em uns comandos e `--app` noutros, `haylen new` e `haylen serve` ficam fora do grupo `app`, o `--config` tira as escolhas de três lugares, e o `haylen.json` tem dois escritores. Na CI, uns 87 passos não têm nome, os jobs seguem padrões diferentes, uma checagem da web se esconde no job da Apple, os pacotes do Android repetem pins da tooling e o ninja, o cmake e o clang-format são instalados pelo pip fora do `uv.lock`.

Desenho:
- O grupo `engine` roda a engine: `engine test` (com `--gpu`, `--graphics-api`, `--sanitizer`, `--shard`, `--target`, `--port` e as bibliotecas do Android), e a checagem do GCC fica em `engine build --compiler gcc`.
- `app test <app>` roda os testes de UI (`--ui-test`, `--device-farm`) e `app check <app>` as checagens de partida e de saída, como `Capability.UI_TESTS` e `Capability.START_CHECK` do `PlatformBackend`, implementadas por cada backend. O `UnifiedLog` vai para o backend da Apple, e `tools/haylen/engine/` fica só com o desenvolvimento da engine.
- Os nomes das APIs gráficas vêm de uma tabela só, todo comando que age num app recebe a pasta pelo `Arguments.add_app`, `haylen new` vira `haylen app new`, o `--config` tem uma fonte só, `--sanitizers` vira `--sanitizer`, os argumentos do servidor vão para `cli/` e os grupos do `devices` vêm das descrições das plataformas.
- Um só `AppManifest.write`, e a camada do tipo de app traz as suas chaves como dados, num fragmento de manifesto que o scaffold junta.
- Na CI, todo passo tem nome, os jobs seguem um padrão (`<plataforma>-sdk`, `<plataforma>-apps`, `<plataforma>-gpu`, `<plataforma>-ui`), a checagem do WebGPU tem o seu job, cada sistema compila o SDK de desktop de um jeito, os pacotes do Android vêm da tooling e o ninja, o cmake e o clang-format entram no grupo de desenvolvimento travado do `pyproject.toml`.
- O `format` confere as mensagens dos commits de um push, e o `haylen engine configure` instala o gancho `commit-msg`.

Achados cobertos: T-001, T-002, T-011, T-012, T-016, T-017, P10 e P16 (regras) e as linhas 16 a 21 das regras.

#### Acceptance criteria

- [ ] Cada comando faz uma coisa, os testes de UI e as checagens de partida são capacidades que um backend de fora também declara, e o backend de teste prova isso.
- [ ] A CI roda com os comandos novos, todo passo e todo job têm nome fixo, e os pins vêm de um lugar só.
- [ ] O código antigo saiu: o `haylen test`, os módulos de plataforma em `engine/`, os segundos escritores e as instalações pelo pip.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num passo ou job sem nome, num job fora do padrão, num pin repetido, num módulo de `haylen.engine` que importa um backend e numa mensagem de commit fora da regra.

#### Attachments

- None

### KB-378

- **Title:** O `core::Engine` vira um núcleo, e cada subsistema vira um plugin que dá o seu serviço
- **Status:** todo
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 10
- **Dependencies:** [KB-365](#kb-365), pelo contrato de plugins v2; [KB-363](#kb-363) e [KB-364](#kb-364); [KB-076](#kb-076), pelos commits B1 a B9; [KB-355](#kb-355), pelos fixtures dos testes.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O `EngineState` guarda uns 60 campos, o `Engine` tem uns 40 getters e 1681 linhas, e o quadro chama cada subsistema numa ordem fixa. Entrada, áudio, assets, conteúdo, cenas, timers, tweens e armazenamento não são plugins, então nenhum plugin os troca. O `Engine` guarda também a tela de erro, a máquina de estados do ciclo de vida, o redesenho por mudança, a capa do app, o áudio em segundo plano, a área segura, a simulação de dobra, os recortes, a barra de status e o lançamento de outros apps. O mixer nasce no `Engine` e vive metade num plugin. Os plugins guardam lógica dos seus contextos: o `DebugPlugin` (760 linhas) junta estatísticas, desenhos, console, inspetor, picking, gizmos, traços, capturas de GPU, rastros de crash e eventos, e o `PlatformPlugin` mistura a ponte, as ações dos leitores de tela e as texturas dos streams de vídeo. As estatísticas do quadro são montadas três vezes. Os autoloads existem só no Lua, com ganchos diferentes dos plugins de um app C++.

Desenho:
- O `core::Engine` é um núcleo: o relógio, o agendador de estágios, o job system, o barramento, o registro de serviços, o registro de tipos, o modelo de erros e fases (`core::AppErrors`), as esperas da partida, a fila do quadro e o profiler.
- Cada subsistema é um plugin que dá o seu serviço: `InputPlugin`, `AudioPlugin` (dono do mixer e de toda a saída), `AssetsPlugin`, `ScenesPlugin`, `TimersPlugin` (timers e tweens) e `StoragePlugin`, ao lado do `Graphics2DPlugin` da fronteira do renderizador. Telas, saídas, acessibilidade e o sistema chegam pelos serviços da plataforma.
- A área segura, a dobra, os recortes, as simulações e a barra de status vão para `platform::ScreenArea`. Os getters do `Engine` saem, e o código pede o serviço.
- O `DebugPlugin` se divide em `DebugDrawPlugin`, `ConsolePlugin` (`debug::Commands`), `InspectorPlugin` (com o provedor nativo do registro de tipos, o picking por provedor de cada renderizador e os gizmos), `ProfilerPlugin` (traços e `debug::GpuCaptures`) e `CrashReportPlugin` (`debug::CrashReports`). O `PlatformPlugin` se divide pelo que liga.
- As teclas das ferramentas de depuração (F2, F3 e F4) valem só numa execução de desenvolvimento ou quando a seção `debug` do `haylen.json` as liga, como o `debug.console` faz com o console, então um app publicado não abre nada por uma tecla. Hoje o F3 e o F4 valem em todo build.
- `debug::Stats` é o único retrato do quadro, com `toJson`, que a página web e a binding Lua leem.
- Um autoload é um plugin com um modo de processo, e o autoload do Lua é um `ScriptedPlugin` no mesmo contrato.
- A ordem do quadro do [KB-036](#kb-036) sai dos estágios deste núcleo, e o [KB-030](#kb-030) usa o inspetor dividido.

Achados cobertos: S-002, L-005 (camadas), L-023 (sem as partes da UI e do texto), S-029, L-022, S-033 e a parte do picking de S-028.

#### Acceptance criteria

- [ ] Cada subsistema embutido é um plugin que um app troca pelo `configurePlugins`, com um teste de troca de pelo menos a entrada, o áudio e os assets.
- [ ] Um app C++ guarda o console sem o inspetor e troca os relatórios de crash sem perder o console, com testes.
- [ ] Um app publicado não mostra estatísticas, desenhos nem o inspetor por uma tecla, a menos que o `haylen.json` ligue, com testes.
- [ ] A ordem do quadro está escrita no `architecture.md` e conferida por um teste, sem alocação nem perda de desempenho nos benchmarks.
- [ ] O código antigo saiu: os getters do `Engine`, os campos dos subsistemas no `EngineState`, o `DebugPlugin` inteiro e as estatísticas montadas fora do `debug::Stats`.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num subsistema guardado no `EngineState` e num getter de subsistema no `Engine`.

#### Attachments

- None

### KB-379

- **Title:** Uma pilha de rede só, no laço do Varn, com uma API pública em C++, e o Poco sai
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 7
- **Dependencies:** [KB-364](#kb-364), pelos donos e cancelamentos; [KB-345](#kb-345); [KB-354](#kb-354), pelo OpenSSL do Varn.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O WebSocket roda no Poco, com uma thread solta por conexão, enquanto o HTTP, os sockets e os servidores vêm dos módulos `http` e `socket` do Varn, só no Lua. O gerenciador de conteúdo usa o cliente HTTP do Varn em C++, mas um app C++ não tem cliente HTTP, porque não inclui o Varn. São duas pilhas de TLS e de sockets, com dois conjuntos de tempos, proxies, certificados e motivos de bloqueio. O WebSocket do navegador compila dentro da biblioteca do núcleo e é escolhido na hora do link entre três definições.

Desenho:
- Uma pilha no laço de eventos do Varn, sem thread por conexão, com a API pública `haylen::net` em C++: `HttpClient` (pedido, stream e download), `WebSocket` e `Socket`, com o dono, os tempos e os motivos de bloqueio que o `WebSocket` tem hoje.
- O transporte do navegador é o serviço da web, `port::WebSocketService` ao lado do `port::NetworkService`, e um port traz o seu.
- O Lua embrulha as mesmas classes.
- O Poco sai das dependências, com os seus patches.

Achados cobertos: S-030, a parte do WebSocket de F-005 e de P-025 e a parte dos sockets de L-032 (camadas).

#### Acceptance criteria

- [ ] Um app C++ faz pedidos HTTP, abre WebSockets e sockets pela API pública, com testes em toda plataforma.
- [ ] Os testes de rede do Lua passam pela mesma pilha, e nenhuma conexão tem thread própria.
- [ ] O código antigo saiu: o Poco, o transporte escolhido no link e a thread por socket.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num `std::thread` solto em `engine/src/net` e numa dependência do Poco.

#### Attachments

- None

### KB-380

- **Title:** A engine recebe a janela e os serviços da plataforma separados, por capacidade, e toda plataforma relata pela API de port
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 9
- **Dependencies:** [KB-376](#kb-376), pelo contrato de host; [KB-378](#kb-378), pelo núcleo.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O `platform::Host` tem 56 métodos puros mais os 50 da janela, e cada capacidade existe em quatro cópias: no `Host`, no `NativeHost`, na fachada estática `platform::Services` e no serviço do port. As plataformas da engine relatam pelo `SystemState` e por relays internos (`BridgeRelay`, `ScreenRelay`, `LinkRelay`, `AccessibilityRelay`, `MemoryWarning`), com outros nomes que os do `port::SystemReports` e do `port::BridgeReplies` que um port usa. As saídas são métodos de todo host, o SDL as escolhe por macros de sistema, e um port não as tem. Os padrões de uma capacidade que falta estão escritos em cada plataforma, como o pedido de todas as telas e a persistência dos dados do usuário. O tema, a bateria, a economia de energia, o estado térmico, o fuso, as línguas e a acessibilidade são lidos a cada quadro, enquanto a rede, o segundo plano e a memória chegam como eventos. O título, o cursor e as janelas focáveis do Android são vazios que fingem sucesso.

Desenho:
- A engine recebe a janela, o `port::Host`, e os `port::Services` instalados, separados. Cada contexto pega o serviço que usa por uma fachada por capacidade, como `platform::SystemFonts`, `platform::VideoDecoders` e `platform::Clipboard`, que responde uma vez quando a capacidade falta. O `platform::Host` fica com a janela e o quadro, e a fachada estática e os repasses do `NativeHost` saem.
- Toda plataforma relata só pelo `port::SystemReports` e pelo `port::BridgeReplies`, e os relays ficam privados do player. As vistas nativas ganham o seu `port::NativeViews`.
- `port::OutputService` com `open`, `close`, `getReport` e `setExternalDisplays`, registrado pelo desktop do SDL, pela Apple no iPhone e no iPad, pelo Android e pela web, e os métodos de saída saem do `Host`.
- O pedido de todas as telas e a persistência dos dados do usuário são serviços que só a web registra.
- `platform::ReportedSystem` guarda cada relato para o próximo app e publica um evento tipado por mudança, e a engine para de ler oito getters a cada quadro.
- O título, o cursor e as janelas focáveis são capacidades que a janela responde uma vez.

Achados cobertos: L-002, L-018 e L-031 (camadas), P-002, P-003 e P-011.

#### Acceptance criteria

- [ ] Cada capacidade da plataforma tem um só caminho, do serviço ao contexto que o usa, e um port tem saídas pelo serviço, com testes no port de teste.
- [ ] Nenhuma mudança do sistema é lida a cada quadro, e cada uma chega como um evento.
- [ ] O código antigo saiu: a fachada estática, os repasses, os relays públicos, os métodos de saída do `Host` e os padrões copiados.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num arquivo de uma pasta de plataforma que inclui um relay ou o `SystemState`.

#### Attachments

- None

### KB-381

- **Title:** Um dono só das fontes, texto em glyph runs e as telas da engine pelo canvas de tela
- **Status:** todo
- **Type:** refactor
- **Priority:** medium
- **Complexity:** 7
- **Dependencies:** [KB-378](#kb-378), que tira a fonte padrão do `Engine`; [KB-076](#kb-076), pelo `graphics::ScreenCanvas` dos commits B1 a B9.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

As fontes têm cinco donos: o `Engine` faz a fonte padrão, o gerenciador de assets guarda fontes por caminho, o `UiPlugin` guarda nomes, famílias, caminhos e revisões e os passa ao atlas do ImGui, o registro de rich text tem a sua família padrão, e o `TextPlugin` monta as buscas das tags `[font]` e é dono das fontes do sistema. Um nome de fonte quer dizer coisas diferentes num tema, num rich text e numa chamada de desenho, e o texto do ImGui e o da engine se moldam diferente. O texto só chega à tela pelo renderizador 2D. A tela de erro, a de atualização, as estatísticas compactas e o progresso do retorno são quatro layouts pequenos feitos à mão sobre o renderizador 2D.

Desenho:
- `text::FontLibrary`, um serviço do plugin de texto, guarda as famílias com nome, a família padrão, os fallbacks do sistema (`text::SystemFontLookup`), as revisões e a recarga. A UI, o rich text, os renderizadores 2D e 3D e a camada de ferramentas do ImGui a leem, e o atlas do ImGui é alimentado por ela só para o `haylen.imgui` e as ferramentas de depuração.
- `text::GlyphRun` é um buffer de quads de glifos com as suas páginas, feito uma vez de um `text::Layout`. O renderizador 2D, o 3D e o `graphics::ScreenCanvas` o desenham com o mesmo material de campo de distância.
- As telas da engine desenham pelo `ScreenCanvas` com um `ui::FallbackLayout`, que não depende do plugin de UI, porque elas precisam funcionar quando a UI do app falhou.

Achados cobertos: S-021, S-022, S-035 e a parte do texto de L-023 (camadas).

#### Acceptance criteria

- [ ] Um nome de fonte quer dizer a mesma família em todo lugar, e uma recarga ou um fallback do sistema roda uma vez.
- [ ] O texto 2D, o 3D e o das telas da engine saem dos mesmos glyph runs, com capturas iguais antes e depois no 2D.
- [ ] O código antigo saiu: os donos extras das fontes e os layouts à mão das telas.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num carregamento de fonte fora da `text::FontLibrary`.

#### Attachments

- None

### KB-382

- **Title:** O armazenamento com seções que cada subsistema registra, e salvar em C++ sem bloquear a thread de quadro
- **Status:** todo
- **Type:** refactor
- **Priority:** medium
- **Complexity:** 5
- **Dependencies:** [KB-378](#kb-378), que faz do armazenamento um plugin; [KB-364](#kb-364), pela `core::SerialQueue`.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O `StoragePlugin` conhece cada subsistema: inclui o mixer e o mapa de ações para salvar os volumes dos barramentos, a tela cheia e as ações, e guarda o estado da navegação, enquanto a UI chama o armazenamento de volta. Cada subsistema novo com preferências precisa mudar o armazenamento. O `UserStorage` e o `SaveSlots` são síncronos e escrevem de forma durável na thread de quadro, e as versões assíncronas existem só na binding Lua, sobre uma fila do plugin.

Desenho:
- `storage::SettingsStore` com seções que cada subsistema registra e serializa sozinho, e `storage::ResumeState` com as seções que a UI registra para a navegação.
- O `UserStorage` e o `SaveSlots` ganham métodos assíncronos em C++, que devolvem uma tarefa na `core::SerialQueue`, e a binding Lua só os embrulha.

Achados cobertos: S-027.

#### Acceptance criteria

- [ ] Um subsistema novo registra a sua seção de preferências sem mudar o armazenamento, com um teste.
- [ ] Um app C++ salva e carrega de forma assíncrona, e nenhuma escrita durável roda na thread de quadro.
- [ ] O código antigo saiu: as inclusões dos subsistemas no armazenamento e a fila da binding Lua.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num arquivo de `storage` que inclui outro subsistema.

#### Attachments

- None

### KB-383

- **Title:** Um `input::InputSystem` com dispositivos registrados por caminho de controle, uma ordem de entrada e ações completas
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 9
- **Dependencies:** [KB-378](#kb-378), que faz da entrada um plugin. O [KB-042](#kb-042) entra sobre este modelo de dispositivos.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

A entrada está espalhada pela engine, com um conjunto fechado de dispositivos e controles: teclado, mouse, toques, oito gamepads e inclinação, e as fontes de um binding são um enum fechado. Um plugin não acrescenta um controle de XR, uma caneta, um volante, um controle MIDI, o controle de um port ou um interruptor de acessibilidade. Cada evento passa pela entrada, por todos os plugins e pela cena de cima, sem consumo, e a UI e o jogo dividem os dispositivos por flags e por dois árbitros de gestos com limites diferentes. O mapa de ações não tem gatilhos, modificadores nem prioridade de contexto, e busca as ações por texto. O voltar passa por dois caminhos, o das cenas e o da navegação. O campo de texto nativo tem três donos, e um id é tomado por um truque de bits.

Desenho:
- O `InputPlugin` dá o `input::InputSystem`. Cada dispositivo implementa `input::Device` e descreve os seus controles por caminho (`<keyboard>/space`, `<gamepad>/buttonSouth`, `<xrController>{left}/grip/pose`), com tipos de controle: botão, eixo, `vector2`, `vector3`, pose e toque. Os dispositivos embutidos estão no mesmo contrato, e as conexões vêm do registro.
- O ponteiro leva a posição no framebuffer e um provedor de raio para o 3D.
- Uma ordem de entrada: depuração, apresentações, UI, UI no mundo, jogo e o que ninguém tratou. Cada estágio toma um aperto, que fica com ele até soltar.
- Uma arena de gestos, dividida pelo `GestureRecognizer` e pelas áreas que rolam da UI, com um conjunto de limites em pontos.
- Ações com contextos de prioridade, modificadores por binding (zona morta, inverter, escala e troca de eixos) e gatilhos (apertar, soltar, segurar, tocar, tocar duas vezes, acorde e sequência). O `CommandBuffer` vira o gatilho de sequência, e as ações são `input::ActionId`, com nomes só no Lua e no JSON.
- O voltar passa por uma cadeia de tratadores na ordem de entrada: apresentações, pilhas de navegação, cena e app. O `Engine::setBackLeavesApp` e o `Plugin::isCapturingBack` saem.
- `platform::TextInput` dá sessões com ids que ele mesmo aloca, e a UI, o campo do app e os plugins abrem cada um a sua. O `AppTextField` sai do `Engine`.

Achados cobertos: S-004, S-005, S-006, a parte do voltar de S-012 e S-032.

#### Acceptance criteria

- [ ] Um plugin registra um dispositivo com os seus controles e o liga às ações, com um teste.
- [ ] Um aperto fica com o estágio que o tomou, e um toque é decidido pela mesma arena na UI e no jogo, com testes.
- [ ] Os testes de entrada do projeto de testes passam em toda plataforma, com mouse, toque, teclado, gamepad e controle de TV.
- [ ] O código antigo saiu: o conjunto fechado de fontes, as flags de captura, o segundo árbitro, o `CommandBuffer`, os dois caminhos do voltar e o id por truque de bits.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha numa leitura de dispositivo fora do `input::InputSystem`.

#### Attachments

- None

### KB-384

- **Title:** O áudio com um dono só, decodificadores registrados e um `audio::Spatializer` com o ouvinte 3D
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 7
- **Dependencies:** [KB-378](#kb-378), que faz o `AudioPlugin` dono do mixer; [KB-076](#kb-076), pelo `audio::Listener` em `Vec3` dos commits B1 a B9. O [KB-191](#kb-191) e o [KB-194](#kb-194) constroem o áudio 3D sobre este cartão.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O ciclo de vida da saída de áudio vive em três lugares: o `Engine` faz o mixer e o limitador e o suspende, retoma e silencia, o `AudioPlugin` trata as interrupções e a pausa com a sua própria conexão de estado do app, e o `StoragePlugin` salva os volumes. Um plugin de áudio que troque o mixer não é dono dele. O `audio::Sound` decodifica só WAV, FLAC, MP3 e Ogg Vorbis, sem um registro de decodificadores, e os barramentos são achados por texto a cada chamada. O som posicional não tem orientação do ouvinte, cones, binaural nem oclusão, e nenhum plugin dá um espacializador.

Desenho:
- O `AudioPlugin` é dono do `audio::Mixer` e de toda a saída, e ouve o estado do app por eventos tipados.
- `audio::Decoder` é uma interface com um registro por extensão e por cabeçalho, usado pelo asset `sound` e pelo streaming, e um plugin acrescenta um formato como qualquer outro.
- `audio::BusId` vem de `createBus` ou `findBus` e é guardado, com nomes só no Lua e no JSON. Os volumes dos barramentos são uma seção do armazenamento do [KB-382](#kb-382).
- `audio::Spatializer` é uma interface com o modelo padrão de pan e distância e backends escolhidos, como os da física 3D. Cada voz tem um `audio::Emitter` (posição, velocidade, cone e abertura), e o ouvinte é o `audio::Listener` em `Vec3` com orientação e velocidade. O 2D põe as suas posições no plano `x` e `y`, com a escala de unidades de cada mundo.
- O ouvinte que segue uma câmera é um componente de nó, nas duas dimensões.

Achados cobertos: S-003, a parte do espacializador de S-015 e a parte do áudio 3D de D-016.

#### Acceptance criteria

- [ ] Um plugin troca o mixer, acrescenta um decodificador e um espacializador, com testes de cada um.
- [ ] Os testes de áudio 2D e a categoria AUD tocam o mesmo som antes e depois.
- [ ] O código antigo saiu: o mixer no `Engine`, os barramentos achados por texto a cada chamada e o ouvinte em `Vec2`.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num arquivo de fora do `audio` e do `AudioPlugin` que controla o dispositivo de áudio.

#### Attachments

- None

### KB-385

- **Title:** Assets tipados, registrados pelo plugin dono do tipo, e todo arquivo do pacote como um asset
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 8
- **Dependencies:** [KB-378](#kb-378), pelo `AssetsPlugin`; [KB-365](#kb-365). O [KB-111](#kb-111), do asset de modelo, nasce sobre este contrato.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O gerenciador de assets guarda `std::shared_ptr<void>` com nomes de tipo em texto e opções em JSON, tem atalhos para `texture`, `font`, `shader`, `vectorImage` e `json`, inclui graphics e texto e registra quatro tipos dentro de si, enquanto todo outro tipo é registrado pelo seu plugin. Os erros são texto, e trocar um tipo pelo nome acontece em silêncio. Vídeos, temas, fontes da UI, pastas de línguas, a fonte padrão, as imagens do rich text e as rasterizações de SVG carregam fora dos assets, então as regras de entrega, as dependências, as estatísticas e a recarga não valem para eles. Os vídeos de um app e os streams de vídeo dos plugins têm dois caminhos de atualização. O conteúdo e os assets se encontram por dois lambdas no construtor do `Engine`, e o transporte e o armazenamento local não são trocáveis. Os tipos de asset de uma dimensão não levam a dimensão.

Desenho:
- `assets::Handle<T>`, um handle forte e tipado com estado e erro tipado, e `AssetType<T>` registrado pelo plugin dono de `T`: o de graphics registra `texture`, `image`, `shader` e `vectorImage`, e o de texto registra `font`. Trocar um tipo nomeia o tipo trocado. O gerenciador depende só de `io`, dos jobs e do barramento.
- Temas, catálogos, vídeos e famílias de fontes são tipos de asset com dependências, como um tema que depende das suas fontes e imagens. A rasterização de SVG numa densidade é uma opção da textura `vectorImage`. O `Plugin::packageChanged` fica só para o estado que nenhum asset guarda.
- `graphics::ExternalTexture` é um serviço só, atualizado a cada quadro pelos seus produtores: um decodificador de vídeo, um stream nativo e uma câmera de XR.
- Cada arquivo chega ao Lua pelo `haylen.assets`, e um módulo pode ter um atalho que o chama.
- `assets::Source` é a interface que o plugin de conteúdo implementa e registra, e `content::Transport` e `content::Store` são interfaces com as classes de hoje como padrão.
- Os tipos de asset de uma dimensão levam a dimensão, com o nome do tipo Lua: `skeleton2d`, `spriteAtlas2d`, `particles2d`, `navMesh2d` e `navMesh3d`, e o mesmo nos desenhos de depuração (`physics2d`, `physics3d`, `navigation3d`, `bounds2d`, `bounds3d`) e nos itens de estatística. O `prefab` do [KB-357](#kb-357) é do núcleo sem dimensão e leva a chave `dimension`.

Achados cobertos: S-016, S-017, S-018, S-020, A-013 e D-015 (com o `prefab` do [KB-357](#kb-357)).

#### Acceptance criteria

- [ ] Um plugin registra um tipo de asset tipado e troca um embutido nomeando-o, com testes em C++ e em Lua.
- [ ] Temas, catálogos, vídeos e fontes seguem as regras de entrega e recarregam pelos assets, com testes.
- [ ] O código antigo saiu: o `shared_ptr<void>`, os atalhos e tipos dentro do gerenciador, os carregadores à parte, os dois caminhos de vídeo e os lambdas do construtor.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num tipo de asset registrado fora do plugin dono e num tipo, desenho ou item de estatística de uma dimensão sem ela.

#### Attachments

- None

### KB-386

- **Title:** Toda chamada que devolve uma promise termina em `Async`, com o cancelamento nas opções, uma forma de erro e um tempo só para as esperas
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 6
- **Dependencies:** [KB-364](#kb-364), pelo `core::Lifetime` e pelo cancelamento; [KB-373](#kb-373); [KB-385](#kb-385), que mexe nas bindings de assets e de conteúdo.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

Umas chamadas que devolvem promises terminam em `Async` e outras não (`graphics.readTarget`, `graphics.captureScreen`, `content.download`, `assets.preload`, `system.clipboard`, `window.setFullscreen`, `scene.preload` e outras), então o nome não diz como o resultado chega. O `PlatformCall` é um segundo tipo que se espera, ao lado das promises do Varn. Há duas formas de falha, e o cancelamento existe só nas chamadas da plataforma, no conteúdo e no `scene.cancelPreload`, cada um do seu jeito. Uma espera com `async.sleep` numa cena que pausa continua durante a pausa e ignora a escala do tempo, enquanto o `timer.after` para.

Desenho:
- Toda função que devolve uma promise termina em `Async`: `graphics.readTargetAsync`, `graphics.captureScreenAsync`, `vectorImage:rasterizeAsync`, `content.prefetchAsync`, `content.checkAsync`, `content.downloadAsync`, `assets.preloadAsync`, `haylen.packageInfoAsync`, `display.requestEveryScreenAsync`, `system.readClipboardAsync`, `system.writeClipboardAsync`, `window.setFullscreenAsync`, `window.setMouseModeAsync`, `scene.preloadAsync` e `bridge.callAsync`.
- A promise do Varn é o único tipo que se espera. O cancelamento é um valor que toda chamada assíncrona aceita nas opções, `{cancel = token}`, feito por `haylen.newCancellation()`, com `cancel()`, e uma chamada cancelada rejeita com o código `cancelled`, que nunca para o app. O `PlatformCall` e o `scene.cancelPreload` saem.
- Uma forma de falha em todo lugar: `{error = message, code = <texto>, data = <tabela ou nil>}` com os campos do módulo, como o terceiro valor do `await`.
- Os domínios de relógio da engine (com escala, sem escala e fixo) são o único tempo do código da thread de quadro. `timer.wait(seconds, {owner, processMode, unscaled})` devolve uma promise, e os timers do Varn ficam para os limites de tempo de I/O, sem aparecer nos docs dos apps.

Achados cobertos: A-007 e S-008.

#### Acceptance criteria

- [ ] Toda função de promise da API Lua termina em `Async`, aceita o cancelamento nas opções e falha com a forma única, com testes de cada módulo.
- [ ] Uma espera numa cena pausada para com a pausa e segue a escala do tempo, num teste.
- [ ] O código antigo saiu: os nomes sem `Async`, o `PlatformCall`, o `scene.cancelPreload` e o `async.sleep` nos docs, nos samples e nos templates.
- [ ] Os docs, o `api-policy.md` e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do Lua falha numa função que devolve uma promise sem o sufixo `Async`.

#### Attachments

- None

### KB-387

- **Title:** A camada SDL só com o SDL, a janela da página web numa classe e um desktop Wayland nativo no Linux
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 8
- **Dependencies:** [KB-380](#kb-380), pelo serviço de saídas e pela janela separada dos serviços; [KB-345](#kb-345) e [KB-347](#kb-347), pelo Linux; o stream do iOS ([KB-341](#kb-341), [KB-349](#kb-349)), pelo `sdl/apple`.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O `sdl/Host.cpp` tem 101 condições de sistema e inclui as classes da Apple e da web sob `#if`, e o `sdl/Runtime.cpp` tem 80, então o comportamento do iOS, do tvOS, do visionOS, do Mac Catalyst e do navegador se esconde num arquivo de todos. O modo de página e o modo Worker da web repetem o mesmo comportamento do navegador em dois hosts, com a mesma frase escrita duas vezes. Os rótulos dos gamepads da web seguem duas regras, uma em cada modo. No Linux, o serviço de desktop é registrado sempre, mas num Wayland cada chamada (`setFrame`, estilos, `setPassthrough`, arrastar) volta sem fazer nada, e os docs dizem que o Wayland roda pelo XWayland. As partes de Wayland do SDL ficam soltas em `sdl/`, e a bateria do Linux é lida por uma thread solta que dorme para sempre.

Desenho:
- A camada SDL guarda só o SDL. O que muda por plataforma chega como serviço ou como peça que a entrada de cada plataforma entrega: o texto, o splash, os gamepads, o ponteiro, a área de transferência e as saídas.
- Uma classe da pasta web guarda o que o navegador faz pela janela de um app nos dois modos (tela cheia, modos do mouse, área de transferência, tela acesa, splash, relatos à página e saídas), e os dois hosts a usam.
- A tabela de fabricantes e a leitura dos ids da Gamepad API ficam numa classe, usada pelos dois modos.
- O Linux tem um desktop Wayland próprio: um serviço de desktop do Wayland, cujas chamadas que o compositor recusa respondem `Unsupported` com o motivo, as telas do Wayland dentro do serviço de telas e as peças de Wayland do SDL em `sdl/linux/`. O desktop do X11 continua para as sessões X11, e os docs dizem o que cada um faz.
- A bateria do Linux segue os sinais de mudança do UPower no laço do GLib.

Achados cobertos: P-004, P-005, P-008, P-027, P-028 e a parte da bateria de L-032 (camadas).

#### Acceptance criteria

- [ ] O `sdl/Host.cpp` e o `sdl/Runtime.cpp` só têm as condições que escolhem recursos do próprio SDL.
- [ ] Os dois modos da web passam nas mesmas checagens de navegador pela mesma classe.
- [ ] Num Wayland, cada chamada do desktop funciona ou responde `Unsupported` com o motivo, conferido numa sessão Wayland sem janela.
- [ ] O código antigo saiu: os `#if` de sistema do SDL, o comportamento da web duplicado, as duas regras dos gamepads e a thread da bateria.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório limita as condições de sistema em `engine/src/platform/sdl/*.cpp` às que escolhem recursos do SDL.

#### Attachments

- None

### KB-388

- **Title:** O headless é um port de verdade, com serviços de teste, e o lançamento de apps tem uma pilha só
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 6
- **Dependencies:** [KB-376](#kb-376) e [KB-380](#kb-380), pelo contrato de host e pelos serviços; [KB-355](#kb-355), pelo CMake dos testes.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O `HeadlessHost` deriva do `platform::Host` direto, com 871 linhas e 106 sobreposições no cabeçalho, e reescreve o que o `NativeHost` faz com outro comportamento, como a densidade de pixels, o estilo, a barra de status e a taxa de quadros. O `haylen-tests`, o `haylen-lua-tests` e o `haylen-headless` rodam sobre essa cópia, então o host que os apps usam só é coberto pelo port de teste. O lançador de apps está escrito duas vezes, no `Player` e no `HeadlessPlayer`.

Desenho:
- O headless é uma plataforma como as outras: `headless::Host` implementa o `port::Host`, desenha no dispositivo nulo e instala `port::Services` de dublês de teste, pelo mesmo adaptador do player.
- Os controles que só os testes usam, como `setStatusBarHeight` e `setGamepad`, vão para uma classe de apoio de `engine/tests/support`.
- `platform::LaunchStack` empilha o lançador com a sua sessão de desenvolvimento, o acesso nativo e os argumentos, e volta a ele. O `HeadlessPlayer` roda o `platform::Player` sobre o host headless, e o seu laço próprio sai.

Achados cobertos: L-003 e L-004 (camadas) e P-023.

#### Acceptance criteria

- [ ] Os dois programas de testes e o `haylen-headless` rodam sobre o mesmo player, os mesmos serviços e a mesma entrada de texto que os apps.
- [ ] O lançamento e a volta de apps passam por uma só pilha, com testes.
- [ ] O código antigo saiu: o `HeadlessHost` paralelo e o segundo lançador.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha numa classe de `engine/src/platform/headless` que deriva do `platform::Host`.

#### Attachments

- None

### KB-389

- **Title:** Uma só linguagem de animação: esqueleto e pose, clipe, animador, e a máquina de estados sem dimensão
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 8
- **Dependencies:** [KB-156](#kb-156) e [KB-157](#kb-157), pela animação 3D na `main`; [KB-357](#kb-357), que faz do animador 2D um componente. O [KB-160](#kb-160) constrói as árvores de mistura sobre este cartão.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

No 2D, `Skeleton` é a instância com pose e `SkeletonData` é o que se divide, e no 3D `Skeleton3D` é o que se divide e `Pose3D` é a instância, então a mesma palavra diz coisas opostas. "Animator" e "Animation" também mudam de sentido: o animador 2D toca quadros de sprite e é aplicado à mão, a animação 2D é uma lista de quadros, e o animador 3D é um componente de nó que toca clipes. A máquina de estados existe só no 2D, sem nada de 2D na sua lógica. Os modos de laço e os tipos de chave têm dois enums iguais, `stepped` e `step` são duas palavras para uma chave, e há dois resolvedores de Bézier que dão respostas diferentes. Os animadores 2D avisam por propriedades de callback, e os outros objetos de animação por `:on`.

Desenho:
- `Skeleton2D` e `Skeleton3D` são a hierarquia imutável que se divide, e `Pose2D` e `Pose3D` o estado de cada personagem. O `SkeletonData` do 2D vira `Skeleton2D`, o estado de ossos e slots vira `Pose2D`, e as trilhas com pesos e transições vão para o `Animator2D`. Lua: `animation2d.newSkeleton(description, atlas)` e `animation2d.newPose(skeleton)`.
- Um clipe é `Clip2D` ou `Clip3D`, feito de trilhas, a sequência de quadros de um sprite é `SpriteAnimation2D`, `ClipPlayer2D` e `ClipPlayer3D` tocam um clipe, e `Animator2D` e `Animator3D` são os componentes de nó com clipes, pose, camadas e transições.
- O contexto sem dimensão `haylen::animation` guarda `animation::StateGraph` e `animation::StateGraphPlayer`, com os estados que nomeiam clipes, e os animadores das duas dimensões o usam. Lua: `haylen.animation`. Os conjuntos direcionais do 2D viram espaços de mistura do grafo.
- `animation::Loop` (`loop`, `once`, `pingPong`) e `animation::Interpolation` (`step`, `linear`, `cubicSpline`, `bezier`) servem as duas dimensões, com um resolvedor só, `math::Easing::solveCubicBezierTime`, com o intervalo de segurança.
- Todo objeto de animação ouve por `:on(event, listener, {owner})`, com os eventos `frame`, `event` e `complete` e a tabela `{name, time, data, frame}`.

Achados cobertos: D-004, D-005, D-018 e D-021, com as partes de animação de A-006.

#### Acceptance criteria

- [ ] As palavras de animação querem dizer a mesma coisa no 2D e no 3D, em C++ e em Lua.
- [ ] Os animadores 2D e 3D usam a mesma máquina de estados, com testes nas duas dimensões, e as capturas da categoria ANI ficam iguais.
- [ ] O código antigo saiu: o `SkeletonData`, o `animator:apply`, os enums duplicados, o segundo resolvedor de Bézier e as propriedades de callback.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num enum de laço ou de interpolação fora de `haylen::animation`.

#### Attachments

- None

### KB-390

- **Title:** A navegação e as estruturas espaciais com a mesma forma nas duas dimensões, e o algoritmo escrito uma vez
- **Status:** todo
- **Type:** refactor
- **Priority:** medium
- **Complexity:** 7
- **Dependencies:** [KB-374](#kb-374), que fixa o padrão dos impactos e das consultas; a varredura de vocabulário do physics3d ([KB-176](#kb-176), [KB-177](#kb-177)), pelo `math::RayHit3D`.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

A navegação 2D e a 3D fazem o mesmo trabalho com outros verbos e outras formas: `navigation2d.newNavMesh` com `mesh:build()` e `findPath(x1, y1, x2, y2, agentRadius)`, que devolve uma vista de um buffer mudado por uma chamada não constante, ao lado de `navigation3d.build`, `buildAsync`, `decode` e `findPath(start, goal, options)`. Os dois `Crowd` dividem o nome e não o sentido: o 2D guia agentes soltos sem malha e o 3D segue caminhos numa malha. O 2D não tem áreas com custo, filtros, ligações, pontos aleatórios, arquivos nem reconstrução por ladrilho. As árvores AABB, as grades de hash e as árvores k-d são o mesmo algoritmo escrito duas vezes, e as consultas espaciais alocam no 2D e enchem a memória de quem chama no 3D. Os impactos de raio do espacial e da navegação têm formas e nomes próprios.

Desenho:
- `navigationXd.buildNavMesh(source, settings)`, `buildNavMeshAsync`, `decodeNavMesh(bytes, name)`, `newSourceGeometry()`, `newCrowd(mesh, options)` e `newAgent(options)` nas duas dimensões.
- `NavMesh2D` e `NavMesh3D` com `findPath(start, goal, options)` que devolve `{points, status}`, `findNearest`, `raycast`, `findRandomPoint`, `newFilter`, `addObstacle`, `addLink` e `encode`. `Crowd2D` e `Crowd3D` presos a uma malha, com os mesmos membros e as leituras em lote. O desvio livre do 2D vira `navigation2d::Avoidance2D`, com `newAvoidance`. As consultas de C++ são constantes e devolvem valores.
- O algoritmo comum vive uma vez num `haylen::spatial` sem dimensão, como modelo de classe sobre os limites de cada dimensão (`spatial::AabbTree<Bounds>`, `spatial::HashGrid<Bounds>`, `spatial::KdTree<Point>`), e `spatial2d::AabbTree2D` e `spatial3d::AabbTree3D` são as classes de cada dimensão, com os mesmos membros, `setAll` e consultas que enchem a memória de quem chama. São dois usuários reais, então o modelo não é especulativo.
- Os impactos compõem o `math::RayHit2D` ou `RayHit3D` com o que acertaram: `spatial2d::SpatialRayHit2D`, `spatial3d::SpatialRayHit3D` e `navigation3d::NavRayHit3D` num `std::optional`, sem flag de acerto e com `point` no lugar de `position`.
- O Lua recebe valores de `math` e opções no fim: `structure:queryCircle(circle)`, `structure:raycast(ray, options)`, `mesh:findPath(start, goal, options)` e `crowd:setTarget(id, point)`. A área de uma árvore se chama `bounds` nas duas dimensões.

Achados cobertos: D-019, D-020, a parte do espacial e da navegação de D-013, a parte do `setAll` de D-012, a parte da navegação e do espacial de D-007 e a parte do `bounds` de D-034.

#### Acceptance criteria

- [ ] A navegação e o espacial das duas dimensões têm as mesmas funções, tipos e opções, conferidos por um teste que compara as referências.
- [ ] Uma correção do algoritmo espacial vale para as duas dimensões, e os benchmarks não perdem desempenho.
- [ ] O código antigo saiu: as cópias do algoritmo, o `findPath` de números soltos, os verbos diferentes e os impactos próprios.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num tipo de impacto de raio que não compõe o `math::RayHit2D` ou `RayHit3D`.

#### Attachments

- None

### KB-391

- **Title:** Uma cena é dona de um `nodes::World`, com as árvores e os subsistemas do seu mundo
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 7
- **Dependencies:** [KB-357](#kb-357), pelo núcleo de nós; [KB-378](#kb-378), pelo `ScenesPlugin`; [KB-363](#kb-363), pelos parâmetros tipados. O [KB-147](#kb-147) e o [KB-033](#kb-033) seguem este cartão.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O `core::Scene` dá os ganchos, um estado e um `ConnectionScope`, e nada do que desenha ou simula. As árvores de nós, os mundos de física e as árvores 3D pertencem a donos do Lua ou a plugins, então um editor não abre, salva nem roda uma cena, duas cenas não têm mundos de física separados por contrato, e os mundos grandes não têm dono. O `Scene::enter` recebe `const std::any&`.

Desenho:
- Depois do núcleo do [KB-357](#kb-357), o `core::Scene` é dono de um `nodes::World`: as raízes das suas árvores 2D e 3D e os subsistemas do seu mundo (física, renderização e o ouvinte de áudio), destruídos com a cena.
- Um asset de cena é um prefab com a chave `dimension` do [KB-357](#kb-357).
- Os parâmetros são um valor tipado ou JSON pelo registro de tipos do [KB-363](#kb-363).

Achados cobertos: S-013.

#### Acceptance criteria

- [ ] Uma cena carrega, entra, pausa, sai e descarrega com o seu mundo, e tudo o que o mundo criou termina com ela, com testes do Lua e do C++.
- [ ] Duas cenas empilhadas mantêm mundos de física separados, num teste.
- [ ] O código antigo saiu: os mundos sem dono e o `std::any` dos parâmetros.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num mundo de física ou numa árvore de nós feito fora de um `nodes::World` nos samples.

#### Attachments

- None

### KB-392

- **Title:** A formatação de números, datas e listas vem do sistema, por um serviço de formatação
- **Status:** todo
- **Type:** refactor
- **Priority:** medium
- **Complexity:** 5
- **Dependencies:** [KB-380](#kb-380), pelos serviços da plataforma.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O `LocaleData.cpp` tem 632 linhas de tabelas escritas à mão, as línguas fora da tabela escrevem toda data só com números, os resultados diferem da formatação do sistema, e nenhum plugin acrescenta dados de uma língua.

Desenho:
- `localization::Formatter` é um serviço. O padrão lê os formatadores de cada plataforma pelo host (`NSDateFormatter` e `NSNumberFormatter`, `android.icu`, `Intl` na web, as funções de NLS do Windows e a ICU no Linux), ou dados do CLDR compilados onde a plataforma não tem.
- As regras de plural ficam na engine, porque são pequenas e completas.
- Um plugin troca o formatador pelo contrato de plugins.

Achados cobertos: S-031.

#### Acceptance criteria

- [ ] Toda língua que o sistema conhece formata datas, números e listas como o sistema, com testes em toda plataforma.
- [ ] Um plugin troca o formatador, com um teste.
- [ ] O código antigo saiu: as tabelas escritas à mão.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha numa tabela de nomes de meses ou de separadores dentro de `engine/src/localization`.

#### Attachments

- None

### KB-393

- **Title:** O vocabulário da API Lua: handles, um verbo para criar e um para acabar, um jeito de ouvir, `save` e `restore`
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 9
- **Dependencies:** [KB-357](#kb-357), pelas APIs dos nós; [KB-386](#kb-386), que renomeia as chamadas assíncronas; [KB-373](#kb-373). A física 2D, a animação e a navegação seguem as mesmas regras nos seus cartões ([KB-374](#kb-374), [KB-389](#kb-389), [KB-390](#kb-390)).
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

A mesma ideia tem várias formas na API Lua. O que o app começa e pode parar é um id em `timer.after` e `audio.play` (com umas 20 funções de módulo que recebem a voz), um handle no tween, nada no `scene.spawn` e uma promise sem handle no `jobs.spawn`. Oito verbos terminam as coisas: `destroy`, `close`, `release`, `kill`, `cancel`, `stop`, `unmount`, `free` e `disconnect`. Os objetos nascem com `newX`, `createX`, `new`, fábricas em minúsculas ou funções de módulo que recebem o pai. Há sete jeitos de ouvir, com propriedades de callback sem dono e o dono posicional do `scene.listen`. Um momento tem dois nomes de evento, e o vídeo diz `'ended'` em vez de `'complete'`. O estado salvo usa cinco pares de palavras. Uns irmãos usam métodos onde outros usam propriedades, e as opções extras são posicionais. Cerca de 20 bindings leem o `owner` à mão, cada evento `:on` confere os nomes à mão com oito frases diferentes, e 40 funções leem opções sem conferir as chaves.

Desenho:
- Tudo o que o app começa e pode acabar cedo devolve um handle: `haylen.Timer` com `cancel()`, `paused` e `active`, `haylen.Voice` com `volume`, `pitch`, `pan`, `position`, `cursor`, `paused`, `active`, `processMode`, `stop(options)` e os efeitos, e um `haylen.Task` de `haylen.spawn(fn, options)` e do `jobs.spawn`. As funções de módulo que recebem um id saem, e o `scene.spawn` também.
- `destroy()` termina um objeto do app, `close()` uma conexão ou um stream e os contêineres da UI, `cancel()` um trabalho que não terminou (o `tween:kill` vira `tween:cancel`, `killTag` vira `cancelTag` e `onKill` vira `onCancel`), `disconnect()` um ouvinte e `stop()` uma reprodução que pode voltar. O vídeo usa `destroy()`.
- `module.newX` faz um objeto solto e `parent:addX` uma parte que termina com o pai, como `audio.addBus`. As fábricas em minúsculas ficam só para valores, como `m.vec3`: `signal.newSignal`, `conversation.newConversation`, `m.newSpring`, os filtros, `m.newShuffleBag`, `m.newWeightedChoice`, `ui.newNavigationStack`, `ui.newNavigationTabs`, `ui.newNavigationSplit` e `ui.newRouter`.
- Um jeito de ouvir um objeto: `obj:on(event, fn, {owner})`, que devolve uma `Connection`, pelo `lua::ObjectEvents` com uma frase só para um evento desconhecido. Os eventos de módulo passam pelo `events.on` e os sinais pelo `sig:connect`. O `ui.onEvent` vira `ui.on('event', …)`, o `scene.listen` sai, e o `debug.addMonitor` e o `debug.addCommand` devolvem uma `Connection`.
- Um evento de objeto usa a palavra do evento do barramento: o socket diz `'connected'`, `'message'`, `'pong'`, `'error'`, `'disconnected'`, `'reconnecting'` e `'closed'`, e o vídeo diz `'ready'`, `'complete'` e `'error'`.
- `save()` devolve uma tabela e `restore(saved)` a aplica, `load` lê um arquivo do pacote e `encode` e `decode` viram bytes. Os nós do [KB-357](#kb-357) usam as mesmas palavras.
- Estado só de leitura é propriedade (`batch.size`, `batch.finished`, `skeleton.bounds`), o estado de um módulo é `name()` com `setName(value)`, e as opções extras vão para a tabela de opções (`voice:stop({fadeOut = 0.5})`).
- `lua::Owners::readOwner(L, options)` lê o dono em toda binding, e as opções passam por um leitor que recebe os nomes aceitos, com o `Table::readField` privado dele. A linha do `owner` é a mesma em toda referência.
- O `api-policy.md` ganha a seção `Objects` e as regras de eventos.

Achados cobertos: A-003, A-004, A-005, A-006, A-009, a adoção do `lua::ObjectEvents` de A-010, A-011, A-012, A-019, A-025, P6 (regras) e a linha 84 das regras.

#### Acceptance criteria

- [ ] Toda a API Lua segue as regras novas do `api-policy.md`, com os testes de cada módulo e os samples, os templates e os docs mudados.
- [ ] Um evento desconhecido e uma opção desconhecida dão a mesma frase em todo tipo, com testes.
- [ ] O código antigo saiu: os ids, os verbos extras, as fábricas em minúsculas de objetos, as propriedades de callback, o `scene.listen`, o `scene.spawn` e as leituras de dono e de opções à mão.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num `Table::readField` fora do leitor de opções, e um teste do Lua falha num objeto que aceita uma propriedade de callback.

#### Attachments

- None

### KB-394

- **Title:** Cada capacidade de cada plataforma é uma instância com o seu estado, com as mesmas palavras em toda plataforma
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 9
- **Dependencies:** [KB-380](#kb-380), pelos serviços por capacidade; [KB-387](#kb-387), que mexe na web e no Linux; o stream do iOS ([KB-341](#kb-341), [KB-349](#kb-349)).
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O estado de cada plataforma vive em membros estáticos (33 na Apple, 27 no Android, 29 no Linux, 14 no Windows, 12 na web), enquanto as camadas de plataforma têm instâncias, e os objetos de serviço só repassam para classes estáticas. Há estáticos dentro de funções que guardam estado, dois padrões de singleton e 16 campos estáticos mutáveis no Java. Os serviços de cada plataforma têm três formas, os monitores começam em lugares diferentes, e acompanhar o sistema usa cinco formas e várias palavras (`observe`, `watch`, `report`, `start`). As portas de cada linguagem têm escopos diferentes: o `JavaBridge` e o `WebPage` (com 70 métodos estáticos) juntam tudo, o `AppleBridge` só a ponte, e as exportações da web estão espalhadas. O `HaylenActivity` guarda a maior parte das capacidades do Android. O cursor e os modos do mouse do Android, que o sistema oferece, são vazios ou recusados sem motivo. Há três formas de avisar uma vez.

Desenho:
- Cada capacidade é uma instância que guarda o seu estado e implementa o seu serviço de `port::`, e as chamadas do sistema (JNI, notificações, delegates) chegam a ela pelo serviço que o runtime instalou. Classes estáticas ficam só para conversões sem estado.
- Uma classe por capacidade em toda plataforma, com o nome do serviço, e um `Services::create` pequeno por plataforma. Os monitores começam no `PlatformService::initialize`.
- Acompanhar o sistema tem as mesmas palavras em toda plataforma: uma classe por relato com o nome do tipo público (`Battery`, `PowerSaving`, `ThermalState`, `TimeZone`, `Languages`, `Theme`, `AccessibilitySettings`), com `observe` e `stop`, e conversores `<Tipo>Reader`.
- A ponte dos plugins é `apple::Bridge`, `android::Bridge` e `web::Bridge`, com o mesmo escopo e o `setAppRunning` no contrato. As peças do JNI ficam numa classe `android::Jni`, as exportações da página em `web/WebExports.cpp`, o `WebPage` se divide em `web::Page`, `web::Editor`, `web::SystemReports`, `web::Bridge` e `web::Streams`, e o `AppleRuntime` sai.
- Uma classe Java por capacidade, a mesma da classe C++ que a chama, e o `HaylenActivity` fica com o seu ciclo de vida, as suas vistas e a sua entrada. O estado do processo no Java fica numa classe só, que diz por que vive mais que a activity.
- O Android mostra o cursor pelo `PointerIcon` e captura o ponteiro pelo `requestPointerCapture`, ou responde `Unsupported` com o motivo escrito.
- Um padrão só de objeto que vive o processo inteiro, um membro estático feito com `*new T()`, sem estáticos mutáveis dentro de funções, e um aviso de uma vez por um membro de cada mensagem.

Achados cobertos: P-009, P-010, P-012, P-018, P-030, P-032, L-021, L-026, a parte dos estáticos de L-027, a parte do aviso de uma vez de L-028 (camadas) e a parte do `AppleRuntime` de P-029.

#### Acceptance criteria

- [ ] Cada capacidade de cada plataforma é uma instância com o mesmo nome em toda plataforma, e o comportamento fica igual nos testes de UI e de plataforma.
- [ ] O Android mostra o cursor e captura o ponteiro, ou responde `Unsupported` com o motivo, com testes no emulador.
- [ ] O código antigo saiu: os estáticos com estado, os repasses, as portas que juntam tudo e o `AppleRuntime`.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num estático mutável dentro de uma função e num membro estático mutável num cabeçalho de uma pasta de plataforma.

#### Attachments

- None

### KB-395

- **Title:** A UI com um runtime próprio da engine, com superfícies, propriedades tipadas e acessibilidade por provedores, e o ImGui só como camada de ferramentas
- **Status:** doing
- **Type:** refactor
- **Priority:** high
- **Complexity:** 10
- **Progress:** Em 2026-12-07 este cartão entrou no [KB-431](#kb-431), cujo plano faz as propriedades e os eventos tipados da UI no bloco 3.
- **Dependencies:** [KB-076](#kb-076), pelo `graphics::ScreenCanvas`; [KB-363](#kb-363), pelo registro de tipos; [KB-381](#kb-381), pela biblioteca de fontes; [KB-383](#kb-383), pela ordem de entrada. O [KB-043](#kb-043) e o [KB-103](#kb-103) seguem este cartão.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

A UI retida usa o ImGui como runtime e o vaza na API pública: nove cabeçalhos públicos incluem `imgui.h`, um inclui o `imgui_internal.h`, o `Context` expõe `ImGuiID` e `ImFont*`, e o `engine/src/ui` faz 423 chamadas ao ImGui, muitas internas. Um contexto só serve as GUIs, o `haylen.imgui` e as janelas de depuração, e trocar o plugin de UI quebra as ferramentas. Um plugin de componente precisa ser escrito com o interno do ImGui, e a UI não desenha em várias superfícies com entrada ao mesmo tempo. O modelo de dados é JSON de ponta a ponta, com uma segunda cópia das propriedades na GUI e eventos de nome e JSON. O `UiPlugin` (1199 linhas) e o `ui::Context` juntam responsabilidades demais. Só a UI acrescenta elementos acessíveis, chaveados pelo `ImGuiID`, e o Android e a web recebem a árvore inteira como JSON a cada mudança.

Desenho:
- Um runtime de UI da engine: o `ui::Gui` faz o layout, o teste de toque, o foco e os ids por nó, e grava uma `ui::DrawList` que uma `ui::Surface` desenha pelo `ScreenCanvas`: a tela, um render target, um quad no mundo ou uma camada de XR, cada uma com a sua projeção de entrada (raios no 3D).
- O ImGui fica como camada de ferramentas, com um contexto próprio para o `haylen.imgui` e as janelas de depuração, que não depende da UI do app. Nenhum cabeçalho público da UI inclui o ImGui.
- Os componentes registram as suas propriedades no registro de tipos, `Gui::set(id, property, value)` é tipado, o JSON passa pelo registro só no Lua e nos arquivos, e os eventos são tipados. A segunda cópia sai.
- O `UiPlugin` se divide em `ui::GuiHost` (montar, camadas e desenho), `ui::ThemeLibrary`, a `text::FontLibrary`, a `ui::ImageLibrary`, o provedor de acessibilidade, o estágio de entrada e a `ui::Navigation` num plugin próprio. O `Context` fica com o estado de cada desenho: a pilha de estilos, as transformações, os recortes e a direção da escrita.
- `platform::AccessibilityTree` é um serviço com provedores: a UI é um, os componentes de nós 2D e 3D são outros, os ids têm o escopo do provedor e as ações voltam a ele. O Android e a web recebem os elementos num layout binário de registros fixos.

Achados cobertos: S-023, S-024, S-025, S-026, a parte da UI de L-023 (camadas), P-033, P15 (regras) e a linha 98 das regras.

#### Acceptance criteria

- [ ] As GUIs desenham na tela, num render target e num quad no mundo, com entrada, com testes e capturas iguais antes e depois na categoria UI.
- [ ] Um plugin escreve um componente sem o ImGui e um provedor de acessibilidade, com testes.
- [ ] Um quadro que repete o anterior não aloca na UI, conferido pelo `test::AllocationTracker`, e os benchmarks de UI não perdem desempenho.
- [ ] Os eventos das GUIs são eventos tipados no canal da sua GUI ou sinais do seu componente, e o `ui::Event` com JSON, a fila por consulta e o `UiPlugin::events` saíram, com testes.
- [ ] O código antigo saiu: o ImGui como runtime das GUIs, o JSON dentro do C++, a segunda cópia das propriedades e a árvore acessível em JSON.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num cabeçalho público que inclui um cabeçalho de terceiros fora da lista permitida e num arquivo de `engine/src/ui` que chama o ImGui fora da camada de ferramentas.

#### Attachments

- None

### KB-396

- **Title:** Ids estáveis de assets e um cache de importação no desenvolvimento
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 6
- **Dependencies:** [KB-385](#kb-385), pelos assets tipados.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

Toda referência de asset é um caminho do pacote, então renomear ou mover um arquivo quebra cada cena, prefab e tema que o nomeia. Os shaders precisam do `haylen app shaders` à mão, e os modelos passam pela ferramenta de importação, à parte. Um editor precisa que a importação rode quando um arquivo muda.

Desenho:
- Um id opcional ao lado de cada asset, resolvido pelo índice do pacote. Os caminhos continuam a API, e os ids são o que as referências salvas guardam.
- O desenvolvimento roda um cache de importação em `build/`, que compila os shaders e converte os modelos quando as suas fontes mudam.

Achados cobertos: S-019.

#### Acceptance criteria

- [ ] Um asset movido continua achado pelo seu id numa cena e num prefab salvos, com testes.
- [ ] Mudar um shader ou um modelo no desenvolvimento os importa sem comando, com testes do servidor de desenvolvimento.
- [ ] O código antigo saiu: a compilação de shaders à mão no ciclo de desenvolvimento.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num id de asset repetido num pacote das amostras.

#### Attachments

- None

### KB-397

- **Title:** Tudo numa classe e num namespace em toda linguagem, com a regra de cada linguagem e o seu teste
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 7
- **Dependencies:** [KB-357](#kb-357), que muda o Lua das amostras de nós; os streams do physics3d e da animação 3D, que mexem nos cabeçalhos de bindings 3D; [KB-393](#kb-393), que muda o Lua das amostras. O JavaScript é do [KB-362](#kb-362) e o Python do [KB-359](#kb-359).
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

O dono pediu que nada seja anônimo, que nada fique fora de um namespace e que toda função viva na sua classe, em toda linguagem. O `NamespaceScopeTest` só lê o C e o C++ de `engine/`, sem os arquivos `.in` nem o C++ de `samples/`, `templates/` e `tools/`. O C++ dos plugins nativos está no namespace global. Há arquivos com vários tipos de topo em C++ (`GlContext` dentro de `Surface.hpp` e os `Scripted*` dentro de cinco cabeçalhos de bindings 3D), em Swift e em Kotlin. O Lua tem 151 `local function` no topo de 77 arquivos, o papel de um namespace anônimo, e o `AGENTS.md` não tem regra para o Lua.

Desenho, uma regra por linguagem, cada uma com as exceções que a plataforma impõe:
- C e C++: nenhum namespace anônimo, nenhuma função ou variável no escopo de namespace, toda classe num namespace com nome e um tipo de topo por cabeçalho. As exceções são as entradas com nome imposto, cada uma só chamando uma classe. O C++ de um plugin nativo vive no namespace do seu id sem os traços, que o template escreve.
- Objective-C e Objective-C++: nenhuma função C nem variável estática no escopo do arquivo, um `@interface` ou `@protocol` por cabeçalho e o prefixo `Haylen` em toda classe da engine.
- Swift: nenhum `func`, `let` ou `var` global, um tipo principal por arquivo com o nome dele e as extensões em `Tipo+Assunto.swift`.
- Kotlin: nenhum `fun`, `val`, `var` ou `typealias` de topo, e uma classe ou `object` de topo por arquivo. Java: uma classe de topo por arquivo com o nome dela.
- Lua: cada arquivo expõe uma tabela de módulo, e as ajudas são funções dessa tabela ou de uma tabela de classe do arquivo, sem `local function` solta.
- `GlContext.hpp`, os `Scripted*3D.hpp` dos bindings 3D e um arquivo por tipo no Swift e no Kotlin das amostras e dos testes de UI.
- Um teste `SourceScopeTest`, com um teste por linguagem e um do seu leitor, lê todo arquivo rastreado, os `.in` e o template de plugin já com os tokens trocados.

Achados cobertos: L-004, L-005 e L-007 (pastas), com a opção da tabela de módulo para o Lua, a tabela de regras por linguagem da revisão de pastas e da de plataformas, a parte do alcance do leitor de L-027 (camadas), a parte de C++ de F-014, P8 (regras) e as linhas 70 a 72 das regras.

#### Acceptance criteria

- [ ] Todo arquivo de toda linguagem do repositório segue a regra da sua linguagem.
- [ ] O `AGENTS.md` tem a regra de cada linguagem com as exceções da plataforma.
- [ ] O código antigo saiu: as funções e os estados soltos, os arquivos de vários tipos e as `local function` do topo.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] O `SourceScopeTest` falha numa violação de cada linguagem, com um teste do próprio leitor.

#### Attachments

- None

### KB-398

- **Title:** Os testes da engine espelham o código, com um nome só para os arquivos de teste e os executores de aparelho numa pasta própria
- **Status:** todo
- **Type:** refactor
- **Priority:** medium
- **Complexity:** 5
- **Dependencies:** [KB-357](#kb-357), os streams do physics3d e da animação 3D e [KB-393](#kb-393), que mexem nos testes; [KB-355](#kb-355), pelo CMake dos testes. Os testes das pastas de plataforma se movem no [KB-399](#kb-399).
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

Testes estão no contexto errado, como o `MaterialTests.cpp` do 2D em `engine/tests/graphics/` e o teste de `haylen.assets` em `engine/lua/tests/io/`. 46 arquivos de `engine/lua/tests` terminam em `LuaTests.cpp` e o resto em `Tests.cpp`, e uns 40 suites terminam em `LuaTest`, num programa que só testa Lua. Um módulo tem duas suites. As suites do 2D não levam a dimensão. O `engine/tests/ui` junta os testes do contexto `ui` com os executores de testes de UI de aparelho, que escrevem a mesma classe de três jeitos. Um teste está dentro da pasta de apoio. Duas funções públicas do Lua não têm teste. Há 71 esperas por tempo em testes para revisar.

Desenho:
- Cada teste fica no caminho do código que testa: `engine/tests/2d/graphics/MaterialTests.cpp`, `engine/lua/tests/2d/graphics/MaterialTests.cpp` e `engine/lua/tests/assets/PackageTests.cpp`, e o teste do `AllocationTracker` sai da pasta de apoio.
- Todo arquivo de teste se chama `<Assunto>Tests.cpp`, e toda suite `<Assunto>Test`, com a dimensão no nome do tipo, como `AabbTree2DTest`, uma suite por assunto e nenhum `Lua` no nome, porque o programa inteiro roda Lua.
- Os executores de aparelho vão para `engine/tests/devices/apple/`, `android/` e `windows/`, com a classe `HaylenUiTestCase` nas três linguagens, e o `engine/tests/ui/` fica só com o contexto `ui`.
- Toda função pública do Lua tem um teste que a chama, como `animation3d.newSkin` e `nodes2d.newPrefab`.
- Cada espera por tempo de um teste tem um prazo que falha o teste, ou sai.

Achados cobertos: F-019 (sem os testes das pastas de plataforma), F-020, D-033 (com o nome `<Assunto>Tests.cpp`), A-023, P14 (regras) e as linhas 4, 6, 56 e 129 das regras.

#### Acceptance criteria

- [ ] Cada arquivo de teste fica no caminho espelhado do código, com um nome só, e o CTest mostra os mesmos testes.
- [ ] Toda função pública do Lua tem um teste que a chama.
- [ ] O código antigo saiu: os testes fora do lugar, os sufixos `LuaTests` e `LuaTest` e os executores dentro de `engine/tests/ui`.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num arquivo de teste fora do caminho do código, numa suite sem `Test`, num `DISABLED_`, num pulo sem frase e numa espera sem prazo.

#### Attachments

- None

### KB-399

- **Title:** As pastas, os alvos e os namespaces da plataforma: um namespace por pasta, o runtime numa pasta própria e cada variante ao lado do seu cabeçalho
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 8
- **Dependencies:** [KB-394](#kb-394), [KB-387](#kb-387) e [KB-388](#kb-388), que mudam as classes que este cartão renomeia; [KB-345](#kb-345) e [KB-347](#kb-347), que mexem no `engine/CMakeLists.txt`; o stream do iOS e o do Linux parados durante a varredura.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

As pastas `android/`, `apple/`, `windows/`, `linux/`, `web/`, `posix/`, `headless/` e `native/` usam o namespace `haylen::platform` com prefixos nos nomes, enquanto `sdl/`, `worker/` e os dispositivos de GPU usam o namespace da pasta com nomes simples, e a web mistura `Web` e `Browser`. Duas classes da web vivem nos namespaces do áudio e da rede e compilam dentro da biblioteca do núcleo. A raiz de `engine/src/platform` junta os fontes de três alvos, e o `haylen-platform` não aparece no `AGENTS.md`. Os fontes escolhidos por sistema seguem quatro padrões, e o `haylen-platform` compila leitores de outros sistemas só para os testes os alcançarem. A ferramenta de conteúdo divide o namespace do contexto `content`. Uns tipos repetem o seu namespace, e "plugin" quer dizer duas coisas dentro da plataforma. Os testes das pastas de plataforma ficam todos numa pasta só.

Desenho:
- Cada pasta de plataforma é o namespace `haylen::platform::<pasta>` com nomes simples: `android::Host`, `android::TextInput`, `apple::Fonts`, `linux::Desktop`, `windows::Accessibility`, `web::AudioOutput`, `headless::Host`. As classes de Objective-C ficam com o prefixo `Haylen`, e `CMAKE_CXX_EXTENSIONS` continua `OFF`, para `linux` não ser uma macro.
- `engine/src/platform/` fica com o contexto da plataforma do núcleo, e o runtime vai para `engine/src/runtime/` com as suas pastas de plataforma. O `haylen-platform` ganha um nome que diz o que guarda, ou se junta ao `haylen-runtime`, e o `AGENTS.md` nomeia cada alvo.
- A saída de áudio do navegador vai para o runtime, como `web::AudioOutput`, e o núcleo não tem lista de fontes da web.
- Toda variante fica em `<pasta do cabeçalho>/<posix|windows|unavailable>/<Classe>.cpp`, como `platform/native/posix/LibraryLoader.cpp`.
- Os leitores de outros sistemas compilam numa biblioteca de objetos que os testes e a sua plataforma ligam.
- `haylen::tools::content` para a ferramenta de conteúdo. Nomes que não repetem o namespace onde há um nome preciso: `gpu::AdapterPreference`, `port::Device`, `input::Recording`, `input::Playback`, `plugins::Registry`, `debug::Window` e `text::Fit`. O `platform::AppPlugin` vira `platform::NativePlugin`, em `engine/src/platform/plugins/`.
- Os testes de cada pasta de plataforma vão para `engine/tests/platform/<pasta>/`.

Achados cobertos: F-005 (sem o WebSocket), F-006, F-007, F-008, a parte dos testes de plataforma de F-019, F-021, F-025, F-026, P-013, P-014, a parte do `LibraryLoader` de P-015, a parte do áudio de P-025, a parte do `AppPlugin` de P-029, L-019 e L-020 (camadas), P4 (regras) e as linhas 62, 67, 68, 69 e 81 das regras.

#### Acceptance criteria

- [ ] Cada arquivo de uma pasta de plataforma está no namespace da pasta, e cada variante de sistema ao lado do seu cabeçalho.
- [ ] Pelo caminho de um arquivo se sabe o alvo em que ele compila, e o núcleo não compila código de nenhum sistema.
- [ ] O código antigo saiu: os prefixos de plataforma, os namespaces emprestados, os padrões extras de variante e os nomes que repetem o namespace.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num arquivo cujo namespace não é o da sua pasta, numa variante longe do seu cabeçalho e num fonte de sistema na lista do núcleo.

#### Attachments

- None

### KB-400

- **Title:** Cada tipo tem um nome único na engine, igual em C++ e em Lua, com a dimensão, e o teste que o guarda
- **Status:** todo
- **Type:** refactor
- **Priority:** high
- **Complexity:** 9
- **Dependencies:** [KB-348](#kb-348), que este cartão amplia e com o qual anda contexto por contexto; [KB-357](#kb-357), [KB-389](#kb-389), [KB-390](#kb-390), [KB-393](#kb-393) e [KB-398](#kb-398), que nomeiam os seus tipos com a regra; os streams do physics3d e da animação 3D.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

Os tipos Lua dividem um conjunto global `haylen.<Nome>`, e dar só a dimensão aos nomes faz nomes colidirem: `graphics2d::Shape` e `physics2d::Shape`, `tiled::World` e `physics2d::World`, dois `QueryFilter3D`, e os tipos do glTF contra os nós, as malhas, os materiais e as câmeras 3D. O C++ e o Lua já discordam onde o nome era vago (`particles2d::Emitter` é `haylen.ParticleEmitter`, `physics2d::World` é `haylen.PhysicsWorld2D`), e o `AGENTS.md` dá `physics3d::World3D` como exemplo enquanto o Lua diz `haylen.PhysicsWorld3D`. 397 arquivos do 2D e 177 do 3D não têm a dimensão no nome, e o `AGENTS.md` diz que um teste a confere, mas o teste não existe. As classes de binding têm dois padrões de nome, e os benchmarks não levam a dimensão.

Desenho:
- Todo nome de tipo é único na engine inteira e igual em C++ e em Lua: o nome Lua é `haylen.` seguido do nome de C++, sem exceção. A dimensão vem sempre, e uma palavra do contexto só onde o nome sozinho colide: `physics2d::PhysicsWorld2D` e `physics3d::PhysicsWorld3D`, `physics2d::CollisionShape2D`, `graphics2d::Shape2D`, `tiled::TiledWorld2D`, `navigation3d::NavQueryFilter3D`, `physics3d::PhysicsQueryFilter3D`, `particles2d::ParticleEmitter2D`, `ParticleSystem2D` e `ParticleEffect2D`, `navigation2d::NavGrid2D` e `NavGraph2D`, `ui::NodeTransform` e `audio::FilterEffect`. Os tipos do glTF cujo nome colide com um tipo da engine levam `Gltf`, como `gltf::GltfNode3D`, `GltfMesh3D`, `GltfMaterial3D`, `GltfCamera3D`, `GltfSkin3D` e `GltfAnimation3D`.
- O exemplo do `AGENTS.md` vira `physics3d::PhysicsWorld3D`.
- Os arquivos levam o nome do tipo (`Camera2D.hpp`, `Body2D.cpp`, `Crowd3DBinding.cpp`), e a classe de binding é o nome do tipo seguido de `Binding`, num arquivo por tipo.
- Os benchmarks levam a dimensão: `Animation2DBenchmark`, `Physics2DBenchmark`, `Particles2DBenchmark`, `Sprites2DBenchmark`, `Nodes2DBenchmark` e `Nodes3DBenchmark`, com os seus alvos, e o benchmark do Lua vai para `engine/lua/bench/`.
- O teste do repositório lê cada `Type<T>::kName` e cada tipo das pastas `2d` e `3d` e falha num nome Lua diferente de `haylen.<nome de C++>`, num nome que dois tipos dividem e num tipo de uma dimensão sem ela.

Achados cobertos: D-001, F-002, F-024, A-020, A-021, a parte dos nomes de D-027, P1 (regras) e as linhas 60 e 61 das regras.

#### Acceptance criteria

- [ ] Todo tipo da engine tem um nome único, igual em C++ e em Lua, com a dimensão onde ela existe.
- [ ] Os arquivos, as bindings e os benchmarks levam o nome dos seus tipos.
- [ ] O código anterior saiu, e uma busca só acha os nomes do desenho nos samples, nos templates, nos testes e nos docs.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] O teste do repositório que o `AGENTS.md` cita existe e falha num nome repetido, num nome Lua diferente do C++ e num tipo de uma dimensão sem ela.

#### Attachments

- None

### KB-401

- **Title:** O projeto de testes com as categorias por dimensão, uma categoria para cada módulo 3D e as regras das amostras guardadas
- **Status:** todo
- **Type:** test
- **Priority:** high
- **Complexity:** 7
- **Dependencies:** [KB-357](#kb-357), [KB-076](#kb-076) e os módulos 3D com o desenho do renderizador; [KB-400](#kb-400), pelos nomes finais.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

Nenhum teste do projeto de testes cobre um módulo 3D: `haylen.physics3d`, `haylen.nodes3d`, `haylen.gltf`, `haylen.animation3d`, `haylen.navigation3d` e `haylen.spatial3d` saem com páginas de referência e sem teste. As categorias do 2D não levam a dimensão nas pastas (`physics`, `animation`, `nodes`, `particles`, `lighting`, `procedural`, `camera`), enquanto as 3D planejadas levam. A categoria `varn` tem o nome da dependência, as fontes divididas não estão numa categoria, e os plugins locais `native-sample` e `platform-sample` têm nomes vagos e papéis que se sobrepõem. Nada confere a forma das amostras, os identificadores, os pacotes dos plugins, os códigos dos testes e os módulos que as amostras usam.

Desenho:
- As pastas do 2D levam a dimensão (`physics-2d`, `animation-2d`, `nodes-2d`, `particles-2d`, `lighting-2d`, `procedural-2d`, `camera-2d`), ao lado das `-3d`, e os prefixos dos códigos ficam como são, porque um código nunca muda. O `samples/tests/README.md` agrupa as categorias por dimensão.
- Categorias 3D de nós, física, glTF, animação, navegação e espacial, com os seus códigos, desenhadas pelo renderizador 3D.
- A categoria `varn` leva o nome do que testa, como `standard-modules`, com o mesmo prefixo. As fontes divididas ficam na categoria dona, e os dois plugins locais ganham nomes que dizem o que testam, ou viram um.
- Guardas (P19): cada amostra tem `README.md`, e uma amostra Lua também `haylen.json`, `source/` e `content/`, sem nada além de `plugins`, `tools` e `ui-tests`; cada identificador é `com.haylen.<produto>`; os pacotes dos plugins são `com.haylen.plugins.*`; cada plugin tem `README.md` e `source/init.lua` (o `music-links` ganha o seu); os códigos de teste são únicos, com o prefixo e no README; as amostras usam só módulos que existem.

Achados cobertos: T-023, D-030, T-024 (sem o README do `embedding`, que o [KB-360](#kb-360) escreve), a parte da categoria `varn` de F-027, P19 (regras) e as linhas 54, 55, 89 e 106 a 108 das regras.

#### Acceptance criteria

- [ ] Cada módulo 3D tem testes com código no projeto de testes, que rodam no player headless e em toda plataforma.
- [ ] As categorias de uma dimensão levam a dimensão na pasta, com os mesmos códigos.
- [ ] O código antigo saiu: as pastas sem dimensão, a categoria com o nome da dependência e os plugins de nome vago.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha numa amostra fora da forma, num identificador ou pacote fora da regra, num código repetido e num módulo que não existe.

#### Attachments

- None

### KB-402

- **Title:** A API Lua completa: os pontos de extensão do C++ em Lua, a prova da exportação e a referência conferida na hora de rodar
- **Status:** todo
- **Type:** test
- **Priority:** high
- **Complexity:** 7
- **Dependencies:** [KB-395](#kb-395), pelo registro de componentes da UI; [KB-385](#kb-385), pelos tipos de asset; [KB-357](#kb-357), pelo contrato de componentes; [KB-393](#kb-393), pelas páginas de referência mudadas.
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

Os tipos de componente da UI, os tipos de asset e os tipos de componente 3D se registram só em C++, e o Lua só os lista. Nenhum teste confere a regra "tudo o que existe em C++ vai ao Lua": 58 classes públicas não aparecem em nenhum arquivo do Lua, a maior parte de propósito, mas a falta fica invisível sem uma lista de exceções. Umas 157 palavras registradas nas bindings faltam nas suas páginas. As referências não seguem um esqueleto: faltam seções de erros, há seções de C++ em oito páginas e os nomes das variáveis dos exemplos variam.

Desenho:
- O Lua alcança todo ponto de extensão do C++: `ui.registerComponent(kind, definition)`, `assets.registerType(name, {extensions, load, loadAsync})` e o registro de tipos de componente dos nós, nas duas dimensões.
- Um teste do repositório segue as inclusões de `engine/include` a partir da camada Lua e falha num cabeçalho público que nenhuma binding alcança, fora de uma lista de exceções com uma frase cada, e o teste contrário falha se uma classe de chave de conteúdo chega ao Lua.
- Um teste do `haylen-lua-tests` percorre cada módulo, as suas classes, metatabelas, propriedades e nomes de enum e falha num nome que a página do módulo não traz ou que não está em camelCase, e numa classe com uma propriedade `x` e um método `setX`.
- Toda referência tem a mesma ordem: título e primeiro parágrafo, `## Functions`, um `## <Tipo>` por tipo Lua com `### Properties`, `## Events` e `## Errors`. Os exemplos nomeiam a variável pelo tipo, e o C++ vai para os guias. O `DocsTest` confere o esqueleto.

Achados cobertos: A-014, A-018, P7 e P13 (regras) e as linhas 27, 28, 31, 57 e 59 das regras.

#### Acceptance criteria

- [ ] Um app Lua registra um componente de UI, um tipo de asset e um tipo de componente de nó, com testes.
- [ ] Cada nome da API Lua está na sua página, e cada página segue o esqueleto.
- [ ] O código antigo saiu: as seções de C++ das referências e os esqueletos diferentes.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Os testes falham num cabeçalho público sem binding fora da lista, num nome da API fora da página e numa página fora do esqueleto.

#### Attachments

- None

### KB-403

- **Title:** O `AGENTS.md` descreve a organização final, e toda regra que um programa enxerga tem o seu teste
- **Status:** todo
- **Type:** task
- **Priority:** high
- **Complexity:** 5
- **Dependencies:** todos os cartões do [KB-358](#kb-358), de [KB-359](#kb-359) a [KB-402](#kb-402).
- **Parent:** [KB-358 · Revisão profunda da organização da engine inteira, para crescer certo](#kb-358)

#### Description

Depois dos cartões do [KB-358](#kb-358), o `AGENTS.md` precisa descrever a organização final e não citar nada que não existe, e as regras que sobram precisam de guarda. As bibliotecas de terceiros escapam do seu dono em três lugares (a Box2D no `Occluder.cpp`, que o [KB-367](#kb-367) tira, o miniaudio no decodificador de vídeo do Android e a Monocypher fora de `content/crypto/`). Uns parsers de formatos binários não têm entrada no fuzzer. Algumas regras são de pouco valor para um teste e precisam de uma decisão escrita.

Desenho:
- O `AGENTS.md` descreve as pastas, as camadas, os plugins, as linguagens e os testes como ficaram, e o `docs/core/architecture.md` também.
- Um teste `test_agents_guide.py` confere que cada caminho citado pelo `AGENTS.md` existe, que cada teste citado existe e que cada frase "um teste do repositório falha em …" tem o seu teste numa tabela.
- Uma guarda por biblioteca de terceiros, na forma da da Jolt: a Box2D só em `src/2d/physics/`, o miniaudio só em `src/audio/`, a HarfBuzz só em `src/text/` e no carregador de fontes do ImGui, o stb_image só em `graphics/Image.cpp`, o nanosvg só em `graphics`, o Clipper2 só em `math/Clipper2.hpp` e a Monocypher só em `content/crypto/`.
- Um registro de fuzzers: cada classe que lê bytes de um formato binário tem a sua entrada no fuzzer.
- As regras que não viram teste, como o inglês do código, a arquitetura x86-64-v2, o nome `value` nos setters, a lista das entradas da raiz, os nomes dos métodos de plugin, as chamadas encadeadas, os formatadores das outras linguagens e o limite de cobertura, ficam com a decisão e o motivo no `docs/tools/testing.md`.

Achados cobertos: P9 e P15b (regras), a parte final de T-027 e as linhas 10, 47, 53, 88, 91, 100, 101, 112, 115, 131 e 136 das regras.

#### Acceptance criteria

- [ ] O `AGENTS.md` e o `architecture.md` descrevem a organização final, e o `test_agents_guide.py` passa.
- [ ] Cada biblioteca de terceiros fica atrás do seu dono, e cada parser binário tem a sua entrada no fuzzer.
- [ ] O código antigo saiu: as inclusões de terceiros fora do dono.
- [ ] Os docs e o `AGENTS.md` descrevem o estado novo, no presente.
- [ ] Um teste do repositório falha num caminho ou teste citado que não existe, numa biblioteca fora do seu dono e num parser sem fuzzer.

#### Attachments

- None

### KB-404

- **Title:** Parar as máquinas de nuvem em execução
- **Status:** done
- **Type:** task
- **Priority:** medium
- **Complexity:** 2
- **Finished:** 2026-11-27
- **Progress:** Pronto. As instâncias `batch5b` e `batch6` estão terminadas, e a VM `windows-kb355-shared` está desalocada. A limpeza dos recursos das sessões está comprovada e o `CLOUD.md` registra o estado atual.

#### Description

Encerrar as máquinas `batch5b` e `batch6` na AWS e `windows-kb355-shared` no Azure, confirmar que nenhuma continua em execução e atualizar o `CLOUD.md`.

#### Acceptance criteria

- [x] As instâncias `batch5b` e `batch6` foram terminadas, sem recursos marcados restantes.
- [x] A VM `windows-kb355-shared` está desalocada, sem IP público nem regra de firewall da sessão.
- [x] O `CLOUD.md` registra o encerramento e a limpeza comprovada.

#### Attachments

- [CLOUD.md](CLOUD.md)

### KB-405

- **Title:** O dispositivo WebGPU não se perde no Chrome do Linux com o SwiftShader
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-12-02
- **Progress:** A causa e a correção estão no `main` (`80ca85b1d`), e os dois defeitos do WebGPU achados depois foram corrigidos na raiz: o patch do emdawnwebgpu (`d3745b3da`) e dois quadros em andamento (`447b96089`), com os testes `LetsGoOfReadbacksBeforeTheirCopiesRan/webGpu` e `TakesAFrameOnlyOnceTheGpuRunsFewerThanItsFramesInFlight`. O job web do Linux roda WebGPU e WebGL2 e passou na execução completa 46941708077.

#### Description

No Chrome do Linux com o SwiftShader, o dispositivo WebGPU da engine se perde cerca de um segundo depois do primeiro desenho, com a mensagem `A valid external Instance reference no longer exists`, e o app recomeça num dispositivo novo, que no runtime de 23 de novembro também se perde. A tela de erro e o começo do `samples/tests` falham no WebGPU do Linux, enquanto o Mac passa em todas as checagens. O Dawn dá essa mensagem quando a última referência ao `WGPUInstance` some, então a primeira suspeita é a engine soltar a sua instância ou não guardá-la depois do primeiro dispositivo. A CI não pega porque o job web do Linux roda só o WebGL2.

#### Acceptance criteria

- [x] A causa é provada e corrigida na raiz, sem esperar a perda nem esconder a recuperação.
- [x] Um teste de regressão falha sem a correção e passa com ela no WebGPU do Linux.
- [x] As checagens web e o começo do `samples/tests` passam no WebGPU do Linux, e o job web do Linux da CI roda o WebGPU também.
- [x] Os docs descrevem o estado novo, no presente.

#### Attachments

- None

### KB-406

- **Title:** O dispositivo Vulkan diz que falta a área de trabalho do Windows, como o Direct3D
- **Status:** todo
- **Type:** bug
- **Priority:** medium
- **Complexity:** 3

#### Description

Por SSH, sem área de trabalho, na GPU AMD V620 da Azure, o `VulkanDeviceTest.LetsGoOfTheSurfacesOfAFrameThatALossAbandoned` lança "The Vulkan device could not make the swapchain of the window (VK_ERROR_FORMAT_NOT_SUPPORTED).", enquanto os testes de swapchain do Direct3D pulam com a frase de que o Windows não dá área de trabalho ao processo. O mesmo teste passa na sessão do console e por SSH na MX110 do notebook. O dispositivo Vulkan precisa reconhecer essa mesma capacidade que falta e dizê-la, em vez de falhar.

#### Acceptance criteria

- [ ] O dispositivo Vulkan diz com uma frase clara que o processo não tem área de trabalho, e o teste pula com essa frase, como os do Direct3D.
- [ ] Um teste confere a frase, e os testes de swapchain passam na sessão do console da Azure.
- [ ] O `rhi.md` descreve o caso.

#### Attachments

- None

### KB-407

- **Title:** A verificação de Release da Apple, do Android e da web confere que o app entregue não nomeia pasta da máquina
- **Status:** done
- **Type:** feature
- **Priority:** medium
- **Complexity:** 6
- **Finished:** 2026-12-02
- **Progress:** A execução completa 46791892416 no `main` (`9571e2506`) passou em todos os jobs, e o Mac da nuvem passou o `main` em `e75c5db53`: 3644 testes, 116 de GPU em Metal e a verificação de caminhos dos builds Release de macOS e do simulador do iOS.
- **Dependencies:** [KB-347](#kb-347), que entrega a checagem do Linux e os mapas das compilações dos apps.

#### Description

A verificação de todo build de Release do Linux lê o executável entregue e os seus símbolos e falha se algum nomeia uma pasta da máquina. A Apple, o Android e a web precisam primeiro mapear as compilações do próprio app: os ajustes do Xcode com o `-ffile-prefix-map` e o mapa de prefixos do Swift, o build do Gradle com o NDK e as bibliotecas do sistema do Emscripten que ficam prontas em `.tools/`. Cada uma roda a sua verificação na sua própria máquina.

#### Acceptance criteria

- [x] As compilações do app mapeiam as pastas da máquina na Apple, no Android e na web.
- [x] A verificação de Release de cada uma lê o que vai para a loja ou para o site e os símbolos e falha numa pasta da máquina, com testes.
- [x] Cada verificação passa na sua máquina, e o `distribution.md` descreve o estado novo, no presente.

#### Attachments

- None

### KB-408

- **Title:** O site do editor web segue a versão 2 do contrato do editor
- **Status:** todo
- **Type:** task
- **Priority:** medium
- **Complexity:** 2
- **Dependencies:** O B7 do renderizador 3D, que leva o contrato do `Module.haylen.editor` para a versão 2.

#### Description

O contrato do editor sobe para a versão 2 porque o `onStats` passa a levar os contadores do desenho em `rendering`, com os nomes do compositor e de cada renderizador, em vez de `drawCalls`, `sprites`, `vertices`, `textureSwitches` e `uploadedBytes` no topo. O site do editor, que vive no seu próprio repositório, lê `stats.rendering` e aceita só o protocolo 2 que o `hello` informa.

#### Acceptance criteria

- [ ] O site lê os contadores em `stats.rendering` e mostra os mesmos números de hoje.
- [ ] O site confere o protocolo 2 do `hello` e diz com uma frase clara quando o runtime fala outro protocolo.
- [ ] O site roda o editor com o runtime web do `main` nos modos página e Worker.

#### Attachments

- None

### KB-409

- **Title:** O `JobSystem` não aloca nada depois de aquecido, mesmo numa máquina carregada
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 4
- **Finished:** 2026-12-02
- **Progress:** A execução completa 46791892416 no `main` (`9571e2506`) passou em todos os jobs, e o Mac da nuvem passou o sanitizer de threads (3644) no `main` `43bd0bb4c`.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

Em máquinas de lote carregadas, o `JobSystemTest.SchedulingWaitingAndParallelForAllocateNothingOnceWarm` falhou duas vezes, com 1072 e com 81584 bytes alocados na thread do quadro, e o `Crowd3DTest.CrossesAPlazaWithAThousandAgentsWithoutAllocatingAsItSteps` falhou uma vez, com 2048 bytes. Quando os workers atrasam, algum contêiner no caminho do quadro cresce mais do que cresceu no aquecimento. O conserto fica no sistema de tarefas, e o teste não é afrouxado.

#### Acceptance criteria

- [x] A causa está provada sob carga, com o tamanho ou a pilha da alocação.
- [x] O sistema de tarefas não aloca depois de aquecido, seja qual for o tempo dos workers.
- [x] Um teste determinístico força o tempo que alocava e falha sem o conserto.
- [x] O clang, o GCC e o sanitizer de threads passam.

#### Attachments

- None

### KB-410

- **Title:** O CI guarda as fontes de cada dependência pelo seu próprio pin, e uma falha de download do GitHub não derruba um job
- **Status:** testing
- **Type:** improvement
- **Priority:** high
- **Complexity:** 4
- **Progress:** No `main` de `9861f887b` a `7cd23b648`, com o conserto da lista vazia em `89f8e91c4`: o R2 recusa o GET com intervalo de um objeto de 0 byte, então as listas são lidas com `s3api get-object` e um job sem fontes não grava lista. Falta a matriz completa do `main` mostrar todas as fontes vindo do bucket.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

Em 30 de novembro, os downloads de assets de release do GitHub responderam HTTP 618 por horas, nas máquinas de lote e nos runners do próprio GitHub, enquanto a página de status dizia que tudo funcionava. Jobs do CI caíram antes de compilar, ao baixar o CPM, o nlohmann/json e as fontes que o Varn pede. A causa é que o cache de fontes do bucket `haylen-ci` é um arquivo só, com uma chave feita do hash de todo o `engine/cmake/haylen-dependencies.cmake` e dos patches. Uma branch que muda um pin, ou o `main` logo depois de uma troca de pin, baixa de novo todas as fontes do GitHub. O CPM, que o build baixa antes de tudo, também precisa vir do bucket.

#### Acceptance criteria

- [ ] Cada fonte de dependência, o próprio CPM e as ferramentas baixadas ficam no bucket por uma chave do seu pin, e um job baixa do GitHub só o que o bucket ainda não tem.
- [ ] Um pin novo numa branch baixa só a dependência nova.
- [ ] Nenhum cache esconde uma falha: a chave muda com o pin e o hash, e o hash é conferido.
- [ ] O `docs/tools/testing.md` descreve as chaves, e um teste do repositório confere a regra.

#### Attachments

- None

### KB-411

- **Title:** O template de app C++ compila no conjunto pequeno do CI, que roda em todo push
- **Status:** done
- **Type:** test
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-12-02
- **Progress:** A execução completa 46791892416 no `main` (`9571e2506`) passou em todos os jobs, o `tests` incluído, que compila o template de C++.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

A troca dos donos por `core::Lifetime` (KB-364) deixou o `templates/cpp/src/App.cpp` sem compilar: ele passava um `std::shared_ptr` como dono do `Bridge::on`. O defeito ficou no `main` até o CI completo de uma branch compilar os apps C++, porque o conjunto pequeno de todo push não compila o template. O conserto está em `b181c2204`, com o dono vindo da cena. Falta a guarda: o template precisa compilar nos testes que rodam em todo push.

#### Acceptance criteria

- [x] O conjunto pequeno do CI compila o `App.cpp` do template de C++, por exemplo pelo projeto consumidor do `haylen engine consumers` ou por um alvo dos testes.
- [x] Um template que não compila falha o job `tests` do Linux e do macOS.

#### Attachments

- None

### KB-412

- **Title:** O teste do trace grava o span do job sem depender do tempo dos workers
- **Status:** testing
- **Type:** bug
- **Priority:** high
- **Complexity:** 2
- **Progress:** No `main` em `2e741e40f` e `1e0ff313d`: o span do job começa antes do trabalho, e os testes de vídeo esperam o decodificador em vez de uma contagem de quadros. Sob carga, os testes corrigidos passaram 0 de 800 falhas, com o clang, o GCC e os dois sanitizers. O `StatsTest.DrawsTheOverlayWithoutAllocating` vinha da política de crescimento do libstdc++ nos buffers do renderizador 2D, e o seu conserto (`fa249e35d`, `aeb4ddc62`) roda a prova no lote 20.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

O `TraceLuaTest.TracesFramesAndJobsIntoAFileOffTheFrameThread` falhou no Linux carregado do lote 14 e no Windows do CI, porque o trace de 4 quadros não teve o span `job`: o trabalho do pool pode rodar depois dos quadros gravados. A causa fica no recorder, se ele perde o span, ou no teste, que precisa rodar o job dentro da janela por construção, sem esperar mais tempo.

#### Acceptance criteria

- [ ] A causa está provada sob carga.
- [ ] O teste é determinístico e ainda prova que o trace grava os jobs fora da thread do quadro.

#### Attachments

- None

### KB-413

- **Title:** Uma árvore de build guarda o toolchain que a configurou e configura de novo quando ele muda, como já faz com o compilador
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 3
- **Finished:** 2026-12-02
- **Progress:** A execução completa 46791892416 no `main` (`9571e2506`) passou em todos os jobs.
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

No Mac da nuvem, uma árvore `build/engine/macos-debug` configurada e quase toda compilada com o Xcode 27.0 foi compilada de novo em parte com o Xcode 27.2, pelo `DEVELOPER_DIR`. Os objetos misturaram a libc++ e os cabeçalhos do SDK das duas versões, e toda suíte de GPU do Metal caiu com o sinal 11 no primeiro teste. A mesma árvore, apagada e configurada de novo com o 27.2, passou nos 128 testes. O tooling já configura de novo uma árvore quando o compilador muda (`tree.clear_for(compilers)`), mas o caminho do compilador da Apple é o mesmo nas duas versões, então a troca do Xcode passou despercebida.

#### Acceptance criteria

- [x] Uma árvore guarda a identidade do toolchain que a configurou: a versão e o build do Xcode e o caminho do desenvolvedor na Apple, e a versão do compilador nas outras plataformas.
- [x] Uma árvore cujo toolchain mudou configura de novo do zero, com uma frase que diz por quê.
- [x] Um teste da ferramenta mostra a troca de Xcode e a nova configuração.

#### Attachments

- None

### KB-414

- **Title:** O app do iPad abre só nas orientações do `haylen.json`
- **Status:** testing
- **Type:** bug
- **Priority:** high
- **Complexity:** 3
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

O projeto de testes declara `"orientation": "landscape"`, mas no simulador do iPad Pro 13 polegadas ele abriu em retrato (a captura do menu tem 2064x2752). O AGENTS.md diz que o `Info.plist` de iPhones e iPads lista exatamente as orientações do `haylen.json`. No iPad, o sistema também olha a chave `~ipad` e a multitarefa, que pede todas as orientações a menos que o app declare tela cheia, então a causa pode estar numa dessas chaves.

#### Acceptance criteria

- [ ] A causa está provada no simulador do iPad.
- [ ] Um app de paisagem abre e fica em paisagem no iPad, e um app de retrato fica em retrato, com o que a Apple documenta para isso.
- [ ] Um teste do backend da Apple confere as chaves do iPad.

#### Progress

- No iPad, o sistema gira e redimensiona a janela de todo app, então um app de uma orientação recebe janelas da outra forma. O motor passou a manter o app inteiro nessas janelas: uma janela que enche a tela na forma errada mostra a tela que pede para girar o aparelho, e uma janela ao lado de outro app encaixa o desenho inteiro. `window.lockOrientation` responde com a recusa no iPad e nas telas grandes do Android. Os testes de interface `OrientationTests` provam os dois casos no simulador do iPad, e os testes de interface da Apple ganharam o início em paisagem, a limpeza sem esperar o ator principal (que travava o executor quando um passo falhava no começo) e a volta das janelas do iPad em blocos de limpeza. Está no `main` até `a15b3ed99`, e o CI completo 47027953053 passou em todos os jobs, com a suíte inteira no iPhone e no iPad.

#### Attachments

- None

### KB-415

- **Title:** As bibliotecas nativas compilam para o visionOS e o Mac Catalyst, e os testes NAT passam no Apple Vision Pro
- **Status:** testing
- **Type:** bug
- **Priority:** high
- **Complexity:** 4
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

No simulador do Apple Vision Pro, o projeto de testes passou em 475 de 479 testes. O NAT-001 a NAT-004 falham com "The native library "native-test" could not be loaded", porque o build do visionOS não compila as bibliotecas nativas: o `native` do `samples/tests/haylen.json` lista `macos`, `ios`, `tvos`, `android`, `windows` e `linux`, sem `visionos`, enquanto os scripts veem o visionOS como `ios` e rodam esses testes. Uma biblioteca nativa precisa compilar em toda plataforma da Apple que o engine roda, ou a plataforma que ela não suporta fica fora dos testes com o motivo.

#### Acceptance criteria

- [ ] As bibliotecas nativas compilam e carregam no visionOS e no Mac Catalyst, onde o engine roda.
- [ ] Os testes NAT passam no simulador do Apple Vision Pro.
- [ ] O esquema e o `docs/reference` dizem quais plataformas o `native` aceita.

#### Progress

- As bibliotecas nativas compilam e ligam para o visionOS e o Mac Catalyst (`248ac55d1`), e o CI completo 47027953053 passou. Falta conferir os testes NAT no simulador do Apple Vision Pro.

#### Attachments

- None

### KB-416

- **Title:** O `haylen app run` reabre o app no simulador da Apple sem perder a frente para a tela inicial
- **Status:** todo
- **Type:** bug
- **Priority:** medium
- **Complexity:** 3
- **Parent:** [KB-021 · Estabilização do tooling, da CI e das ferramentas de desenvolvimento](#kb-021)

#### Description

O `tools/haylen/platforms/apple/apple_launcher.py` abre o app no simulador com `simctl launch --terminate-running-process`. No simulador do Apple TV, quando o app que roda está na frente, o tvOS enfileira a volta para a tela inicial ao fechá-lo e a executa logo depois que o app novo abre, então o app vai para o segundo plano 0,3 s depois de começar, ainda rodando. O Mac da nuvem provou isso nos logs do PineBoard em 2026-12-01 (sem falha, sem jetsam e sem vigia de tempo), e a corrida alterna entre aberturas seguidas. Um segundo `haylen app run` no Apple TV pode, assim, deixar o app escondido.

#### Acceptance criteria

- [ ] A causa está confirmada pelos logs do sistema no simulador do Apple TV e conferida no iPhone, no iPad e no Vision Pro.
- [ ] O `haylen app run` fecha o app e abre de novo por um sinal do sistema, sem espera fixa, e o app novo fica na frente em toda abertura seguida.
- [ ] Um teste do launcher da Apple cobre a ordem dos comandos, e o `docs/reference/commands.md` diz como o comando reabre o app.

#### Attachments

- None

### KB-417

- **Title:** Texto e caminhos que mudam a cada quadro reaproveitam a memória do quadro anterior
- **Status:** todo
- **Type:** improvement
- **Priority:** high
- **Complexity:** 6
- **Parent:** [KB-267 · Revisão de desempenho da engine inteira, medida nos aparelhos modestos, na web e nos desktops: shaders de…](#kb-267)

#### Description

O benchmark de renderização no Mac da nuvem (Apple M4, Metal, em 2026-12-01) mediu, por quadro, 7202 alocações e 3489,62 KB na linha "Text, 200 labels changing every frame" e 346,6 alocações e 44,5 KB na linha "Paths changing every frame". O conteúdo muda por desenho do teste, mas o layout de texto, os glyph runs, a tessellation dos caminhos e os buffers do renderizador devem reaproveitar o armazenamento do quadro anterior, como fazem as engines de ponta, para que mudar um texto ou um caminho não aloque proporcionalmente ao tamanho dele.

#### Acceptance criteria

- [ ] A causa de cada alocação das duas linhas está medida com o `test::AllocationTracker`.
- [ ] Mudar o texto de rótulos já vistos e mudar a forma de um caminho reaproveitam a memória, com testes que mostram zero alocações depois de aquecido para conteúdos de tamanho já visto.
- [ ] O benchmark mostra a queda nas duas linhas no Mac e no Linux, e a doc de texto e de caminhos explica o reaproveitamento.

#### Attachments

- None

### KB-418

- **Title:** Os tipos da física 3D se registram no registro de tipos
- **Status:** todo
- **Type:** improvement
- **Priority:** medium
- **Complexity:** 4
- **Dependencies:** [KB-363](#kb-363)

#### Description

Nenhum tipo da física 3D (`physics3d::Body3D`, `SoftBody3D`, `CollisionShape3D`, as juntas, o personagem, o veículo e o mundo) está no `core::TypeRegistry` do engine, embora o AGENTS.md peça que todo tipo que as ferramentas usam pelas propriedades se registre por um `describe` ao lado da sua classe. Sem isso, o inspetor de depuração não mostra os corpos 3D e os tweens não animam as propriedades deles pelo nome. O stream da física achou a falta ao acrescentar o amortecimento interno dos corpos macios (`SoftBody3D::Options::damping`).

#### Acceptance criteria

- [ ] Cada tipo público da física 3D tem o seu `describe` com campos, getters, setters e métodos, e as marcas `serialize`, `animate` e `inspect` onde valem, com unidades em metros, quilos e segundos.
- [ ] O `Physics3DPlugin` registra os tipos no `start`, antes de qualquer uso.
- [ ] Testes em C++ e em Lua leem e escrevem propriedades pelo registro, um tween anima uma propriedade de corpo pelo nome e o `debug::TypeInspector` lista um corpo vigiado.
- [ ] A doc de tipos e o guia da física 3D citam o registro.

#### Attachments

- None

### KB-419

- **Title:** Os ajudantes da física 3D vivem até o `destroy` ou o fim do mundo, mesmo sem a referência do Lua
- **Status:** testing
- **Type:** bug
- **Priority:** high
- **Complexity:** 5

#### Description

O stream da física achou que o coletor de lixo do Lua apaga do mundo um ajudante da física 3D quando o script larga a referência dele: um caixote que boia num campo de empuxo fica em y -0,03 enquanto o script guarda o campo e cai para y -19,62 em 2 s depois que o script larga a referência e coleta o lixo. A causa está em `engine/lua/src/3d/physics/ScriptedHelper3D.hpp`, onde cada ajudante é membro da sua userdata. Isso quebra o contrato da referência, que diz que o campo age até ser destruído ou até o fim do seu mundo, como os corpos, as juntas e os corpos macios. Os ajudantes afetados são os campos de força, os lançamentos de raio e de forma, as pegas, os personagens, os veículos de rodas e de esteiras, os barcos, a física de glTF e os ragdolls.

#### Acceptance criteria

- [ ] O mundo é dono de todo ajudante até o `destroy` ou o fim do mundo, e a userdata do Lua é uma referência cujo `valid` fica falso depois de qualquer um dos dois.
- [ ] Cada tipo de ajudante tem um teste que larga a referência, coleta o lixo e confere que o ajudante continua agindo, e um teste de que o `destroy` e o fim do mundo invalidam a referência.
- [ ] As páginas de referência de cada ajudante descrevem o tempo de vida.

#### Attachments

- None

### KB-420

- **Title:** O teclado do Android começa uma vez só em cada campo que recebe o foco
- **Status:** done
- **Type:** bug
- **Priority:** high
- **Complexity:** 4
- **Finished:** 2026-12-02
- **Progress:** A execução completa 46791892416 no `main` (`9571e2506`) passou em todos os jobs, os testes de UI do Android incluídos.

#### Description

O teste de UI `theKeyboardStaysOpenWhenTheFieldIsTappedAgain` falhou no CI da `main` com o teclado em maiúsculas: a tela mostrava "M" e o teste procurava "m". A causa estava em `HaylenEditText.apply`, que reiniciava o método de entrada três vezes numa troca de campo (`setInputType`, `restartInput` e `setText`), e o teclado lia o campo por conexões que o reinício seguinte já tinha fechado, errando o estado de maiúsculas. A correção é o `HaylenTextInput`, com dois `HaylenEditText` escondidos que se revezam: o campo que começa a editar vai para a vista que o método de entrada não está servindo, que recebe o tipo, as opções, o texto e a seleção antes do foco, de modo que o teclado começa uma vez só, já no campo certo.

#### Acceptance criteria

- [x] O teclado começa uma vez só em cada campo que recebe o foco, com o teste de UI `theKeyboardStartsOnceOnTheFieldThatTakesTheFocus`, que falha sem a correção.
- [x] Os testes `TextInputTests` passam no emulador (6 de 6, duas vezes) e no CI completo do stream (run 46714730302).
- [x] A doc de entrada de texto e a de build descrevem o comportamento.
- [x] O CI completo da `main` passa com a correção.

#### Attachments

- None

### KB-421

- **Title:** As conclusões de troca de cena do `SceneManager` recebem um dono `core::Lifetime`
- **Status:** todo
- **Type:** bug
- **Priority:** medium
- **Complexity:** 3

#### Description

O AGENTS.md pede que toda conclusão de uma operação da engine receba um dono `core::Lifetime`, para que nenhum callback rode para um dono que já acabou. As conclusões de troca de cena do `SceneManager` não recebem dono: o stream do renderizador 3D achou isso ao revisar os testes cujas esperas desistem, e nos testes de `SceneManagerTests` os resultados das conclusões tiveram de ficar antes da fixture da engine, porque o `Engine::stop` resolve uma troca pendente com `Dropped`. Com o dono, a conclusão de quem acabou nunca roda.

#### Acceptance criteria

- [ ] Toda API do `SceneManager` que recebe uma conclusão recebe também um dono `core::Lifetime`, e a conclusão de um dono que acabou não roda.
- [ ] A binding Lua usa o dono padrão de `lua::Owners::pushDefault`, como as outras APIs que registram callbacks.
- [ ] Testes em C++ e em Lua mostram que a conclusão de um dono que acabou não roda, e os testes de `SceneManagerTests` não dependem mais da ordem de declaração.
- [ ] A doc de cenas descreve o dono.

#### Attachments

- None

### KB-422

- **Title:** Todo teste de 3D mostra a cena em 3D pelo renderizador 3D
- **Status:** testing
- **Type:** improvement
- **Priority:** high
- **Complexity:** 7

#### Description

O dono pediu que tudo o que é 3D apareça em 3D. Os testes da física 3D (P3D-001 a P3D-017) e o teste de navegação 3D `navigation/flight.lua` simulam em 3D, mas desenham uma vista lateral achatada, feita antes de existir o renderizador 3D: os corpos aparecem como contornos projetados de lado, e a água, o barco, o tecido e o balão como formas planas. Com o renderizador 3D, cada um desses testes mostra a cena com uma câmera em perspectiva, luz, sombras e as malhas dos corpos, a superfície das ondas e as malhas que os corpos macios deformam. O renderizador 3D continua sem depender da física e da navegação, e o projeto de testes junta os dois em Lua. Uma vista achatada só fica onde a própria capacidade é plana, como um mapa ou um perfil que o teste explica.

#### Acceptance criteria

- [x] P3D-001 a P3D-017 e `navigation/flight.lua` desenham com o renderizador 3D, com câmera em perspectiva que a pessoa gira e aproxima, luz e sombras, mantendo as checagens de cada teste.
- [x] A água mostra a superfície das ondas, o tecido, as cordas e o balão mostram as malhas que se deformam a cada passo, e os personagens, os veículos e os ragdolls mostram as suas formas.
- [ ] As capturas de cada teste em iPhone, Apple TV e desktop são conferidas de perto e vão para a pasta de capturas do dono.
- [x] O guia da física 3D e o README do projeto de testes descrevem as vistas.

#### Progress

- Está no `main` de `759011762` a `508076fed`: as formas de colisão 3D dão os triângulos da sua superfície (`shape:triangles()`), as ondas de Gerstner dão a superfície e as normais numa grade (`waves:sampleGrid`), um `FloatBuffer` vale onde a API Lua recebe bytes, e P3D-001 a P3D-017 e o NAV-001 desenham com o renderizador 3D numa vista que enquadra a cena inteira olhando de cima a 35 graus. As comparações mostram cada mundo num painel com a sua câmera, lado a lado ou um sobre o outro, conforme a forma da área. Todas as checagens ficaram iguais, e o projeto de testes headless passou com 483 testes. As capturas do desktop em janela larga e alta estão na pasta do dono como `2026-12-03-physics-3d-<código>-<wide|tall>.png`. Faltam as capturas do iPhone e da Apple TV no Mac da nuvem.

#### Attachments

- None

### KB-423

- **Title:** A leitura do cache do bucket R2 no CI não estoura o tempo
- **Status:** testing
- **Type:** bug
- **Priority:** high
- **Complexity:** 4

#### Description

Em 2026-12-02, três jobs do CI completo falharam antes de rodar qualquer teste porque a leitura do cache no bucket `haylen-ci` estourou o tempo: o shard 1/2 do sanitizer de threads da run 46877545879 e o slice do simulador do iOS da run 46805583294, com `aws s3api get-object` e "Read timeout on endpoint URL", e um job de macOS no runner do Mac da nuvem, cuja leitura "did not answer". Um job que falha pela infraestrutura esconde o resultado do código e obriga a rodar de novo. A causa pode ser o tamanho dos arquivos de cache, o tempo de leitura padrão da AWS CLI, a quantidade de leituras ao mesmo tempo ou o próprio R2, e precisa ser medida antes de mudar qualquer coisa.

#### Acceptance criteria

- [x] A causa está medida com o tamanho de cada arquivo lido, o tempo de cada leitura e o momento de cada falha.
- [x] A correção ataca a causa, como uma leitura em partes ou um tempo de leitura configurado pela documentação da AWS CLI, sem repetir a leitura até passar.
- [x] Um CI completo roda sem falha de leitura do cache, e o `testing.md` descreve o comportamento.

#### Progress

- A causa: `aws s3api get-object` grava o corpo da resposta só depois que as novas tentativas da biblioteca da AWS terminaram, então um corpo que o R2 para de enviar no meio falha depois dos 60 s do tempo de leitura, sem nova tentativa. As mensagens de erro agora dizem o comando, a chave, o tamanho e os segundos.
- A correção lê com `aws s3 cp` e o cliente de transferência clássico da AWS CLI, configurado em `.github/actions/caches/aws-cli.config`, cujo comportamento documentado lê de novo um corpo que para, dentro do número de tentativas da própria CLI. Está no `main` no commit 339983cae, com testes em `test_ci_caches.py` e o comportamento em `docs/tools/testing.md`.
- O CI completo da branch, run 46956341219, passou com 37 jobs e 1474 leituras de cache e de fontes, sem nenhuma falha de leitura. Em 2026-12-03, o job "Android GPU tests" da run 47021459675 falhou de novo com o cliente clássico: a leitura de `varn_openssl_source` de 48.905.843 bytes terminou depois de 139 s com "Connection reset by peer" do R2. A leitura que para no meio está resolvida, mas uma conexão que o R2 derruba ainda falha o job, e a causa dessa queda precisa ser medida. A segunda causa está provada: a cópia do botocore que a AWS CLI v2 traz só lê de novo um corpo que parou por tempo, e uma conexão derrubada no meio do corpo vira um erro que nada repete, então a parte tinha uma tentativa só. A leitura passou a usar o cliente CRT da CLI com no máximo 10 pedidos ao mesmo tempo, ambos ajustes documentados da CLI, que lê de novo uma parte derrubada ou parada e ainda falha o job com a frase de BucketError quando a leitura falha de verdade. Uma lista vazia de fontes não é lida, porque o R2 recusa a leitura em partes de um objeto vazio. Um teste roda o `aws s3 cp` de verdade contra um servidor falso que derruba o primeiro corpo. Está no `main`, e o CI completo 47028450273 passou em 37 jobs com 1530 leituras sem nenhuma falha. O Varn tem uma cópia antiga das ações, cujo `restore` passa o `zstd` direto para o `tar`, que no macOS fecha o cano antes do fim, e precisa da mesma leitura por arquivo e do mesmo cliente na sua próxima janela.

#### Attachments

- None

### KB-424

- **Title:** Um quadro que repete o anterior não inicia uma thread do pool de tarefas
- **Status:** testing
- **Type:** bug
- **Priority:** high
- **Complexity:** 4

#### Description

Em 2026-12-03, os testes `Renderer3DTest.DrawsAFrameThatRepeatsWithoutAllocating` e `RunsTheAmbientOcclusionInAFrameThatRepeatsWithoutAllocating` viram 48 bytes reservados num quadro repetido, no Linux do CI e no sanitizer de threads, só em algumas execuções. A causa está provada com a pilha: o `TaskPool` do Varn inicia seus workers aos poucos, na thread que posta quando nenhum worker está livre, então o `parallelFor` que o renderizador 3D chama a cada quadro faz a thread do quadro criar uma thread do sistema numa máquina lenta ou carregada. Isso quebra a regra de que um quadro que repete o anterior não reserva memória e causa um engasgo. A correção dá ao Varn um jeito documentado de iniciar todos os workers do pool de uma vez, que o `core::JobSystem` usa, com o Varn mantendo o seu commit único e o Haylen fixando o novo commit.

#### Acceptance criteria

- [x] O Varn inicia todos os workers do pool de tarefas quando pedido, com testes e documentação, num commit único com a mesma versão.
- [x] O `core::JobSystem` pede isso, e nenhuma thread do quadro inicia um worker.
- [x] Um teste do `JobSystem` com todos os workers ocupados prova que agendar não reserva memória e falha sem a correção.
- [x] Os testes do renderizador 3D passam no Linux e no sanitizer de threads do CI completo.

#### Progress

- O Varn ganhou `TaskPool::startThreads()`, que inicia todos os workers do pool de uma vez, com testes e documentação, no commit único `baea289` com a mesma versão `v0.0.1`, cuja tag e release foram refeitas. O `core::JobSystem` o chama ao nascer, e o teste `JobSystemTest.AFrameWhoseWorkersAreBusyStartsNoThread` prova que agendar com todos os workers ocupados não reserva memória e falha sem a correção (o pool começa com 0 threads em vez de 15 e o quadro reserva 616 bytes). Está no `main` em `2418715a0`. O CI completo 47021459675 passou em todos os jobs, com os sanitizers e os testes do renderizador 3D, depois de rodar de novo os dois jobs que caíram por infraestrutura (a conexão do R2 no KB-423 e o simulador que o GitHub desligou).

#### Attachments

- None

### KB-425

- **Title:** O teclado do Android volta depois que o aparelho gira com um campo editando
- **Status:** testing
- **Type:** bug
- **Priority:** high
- **Complexity:** 4

#### Description

Em 2026-12-03, o teste de interface `TextInputTests.theFieldKeepsItsTextAndItsFocusWhenTheDeviceTurns` do Android falhou no CI completo 47054539508: depois que o emulador gira com o campo do GUI-005 editando, o teclado não aparece em 60 segundos, e a tela mostra só a página do teste. O mesmo teste passou nas execuções 47027953053, 47034830511 e 47021459675, então a falha depende do tempo. Na execução 47092866035 o teste `theKeyboardComesBackAfterItHid` falhou do mesmo jeito, com "The keyboard of the system does not show". Um teste instável é um defeito, e a causa tem de ser achada: o campo nativo escondido que perde o foco na recriação da janela, a ordem em que o `HaylenTextInput` pede o teclado depois de girar, ou o próprio teste, sem afrouxar nada.

#### Acceptance criteria

- [x] A causa está provada no emulador, com o logcat e a ordem dos eventos de foco e do teclado.
- [x] A correção ataca a causa, e o teste passa muitas vezes seguidas no emulador sob carga.
- [x] O CI completo passa no job dos testes de interface do Android.

#### Progress

- As causas não eram do motor, e cada uma foi provada com um app nativo de `EditText` sem nada do Haylen. O teclado de código aberto da imagem `default` do emulador perde as teclas de letras quando a tela gira enquanto o app volta, então o job `android-ui` roda na imagem `google_apis` do Android 37, que traz o Gboard, o teclado da maioria dos celulares. Com 2 núcleos, os serviços do Google enchiam a CPU e a interface do sistema travava, então o emulador recebe todos os núcleos do runner. Teclas injetadas chegam duas vezes quando o teclado ainda carrega, porque o Android entrega ao campo a tecla que o teclado não respondeu em 2,5 s, então os testes digitam tocando as teclas da tela, e só as teclas pela sua posição, nunca as sugestões que o Gboard mostra mesmo num campo sem sugestões. Está no `main`, e o CI completo 47196852494 passou, com a suíte inteira 5 vezes seguida no emulador local a partir do zero e com carga.

#### Attachments

- None

### KB-426

- **Title:** Os testes de interface do iOS rodam estáveis no runner de macOS do GitHub
- **Status:** todo
- **Type:** bug
- **Priority:** medium
- **Complexity:** 3

#### Description

Em 2026-12-03, na execução 47092866035, o teste `TextInputTests.testTheEndOfThePageScrollsAboveTheKeyboard` do iOS falhou duas vezes com "Failed to launch com.haylen.tests: Timed out attempting to launch" no `HaylenUITestCase.swift:49`, num runner do GitHub. Uma falha que depende do tempo é um defeito: a causa tem de ser medida, como o tempo que o app leva para abrir no simulador com a carga do runner, o que o app faz antes do primeiro quadro, ou o limite de abertura do XCUITest, sem afrouxar o teste. A mesma falha voltou na execução 47176100242. Na execução 47190010708, a central de notificações do simulador "iPhone 18 Pro" não carregou seus apps em 15 minutos depois de ligar. As duas falhas são do simulador no runner `xcode-27` do GitHub sob carga, e uma saída a medir é rodar o job no Mac da nuvem do projeto, que precisa de `sudo xcodebuild -runFirstLaunch` feito pelo dono.

#### Acceptance criteria

- [ ] A causa está medida com o tempo de abertura do app e os logs do simulador da execução.
- [ ] A correção ataca a causa, e o teste passa muitas vezes seguidas sob carga.

#### Attachments

- None

### KB-427

- **Title:** O compilador de shaders reescreve `continue` e `return` dentro de laços para os alvos de GLSL ES
- **Status:** todo
- **Type:** improvement
- **Priority:** medium
- **Complexity:** 5

#### Description

O compilador de GLSL ES 3.0 do SwiftShader 4.0.0.1, que o emulador do Android usa no CI, compila errado um `continue` (o pixel sai do laço) e um `return` dentro de um laço (lixo na imagem), como mostrou o espelho dos reflexos de tela. Os shaders do motor já não usam essas formas e um teste do repositório as recusa, mas os shaders dos apps chegam ao `glsl300es` pelo `haylen-shaderc`, e só o compilador protege os apps. A escolha é uma reescrita no compilador para os alvos de GLSL ES, que transforma `continue` e `return` dentro de laços em condições do próprio laço sem que quem escreve o shader perceba, como os tradutores de shaders fazem com os defeitos de drivers, em vez de proibir uma forma comum da linguagem. Quando a reescrita existir, o teste do repositório que recusa essas formas nos shaders do motor sai, e os shaders voltam a ser escritos do jeito mais claro.

#### Acceptance criteria

- [ ] O `haylen-shaderc` reescreve `continue` e `return` dentro de laços nos alvos de GLSL ES, com testes do compilador que comparam o resultado.
- [ ] Os testes de GPU do 3D passam no SwiftShader antigo com shaders que usam essas formas.
- [ ] O motor fixa a nova versão do compilador, e o teste que recusa essas formas sai junto com a documentação da regra.

#### Attachments

- None

### KB-428

- **Title:** A escuta do mixer ouve exatamente o que a saída da plataforma toca, mesmo com a máquina carregada
- **Status:** todo
- **Type:** bug
- **Priority:** medium
- **Complexity:** 4

#### Description

Em 2026-12-03, no lote Linux batch33, o teste `AudioTapTest.HearsWhatTheOutputOfThePlatformPlays` falhou sob o ThreadSanitizer em `engine/tests/audio/AudioTapTests.cpp:273`: a parte que a saída tocou, a partir do ponto em que a escuta abriu, não era igual quadro a quadro ao que a escuta ouviu. O mesmo teste passa nos sanitizers do CI, então a falha depende do tempo. A causa tem de ser achada, como blocos que a escuta perde ou repete quando a thread da saída atrasa, a fila da escuta que transborda, ou o próprio teste que compara um trecho que a saída ainda não terminou, sem afrouxar nada.

#### Acceptance criteria

- [ ] A causa está provada sob carga com o ThreadSanitizer.
- [ ] A correção ataca a causa, e o teste passa muitas vezes seguidas sob carga.

#### Attachments

- None

### KB-429

- **Title:** O primeiro desenho 3D não lê o pacote de shaders inteiro na thread do quadro
- **Status:** todo
- **Type:** bug
- **Priority:** high
- **Complexity:** 6

#### Description

Em 2026-12-03, a investigação das capturas em pedaços mediu que a primeira vista 3D de um app lê o `mesh3d.shader` inteiro na thread do quadro: o pacote é JSON com módulos em base64, tem 21,5 MB no Linux e 7,7 MB no Mac, e a leitura levou cerca de 6 s com o AddressSanitizer no Docker, cerca de 1 s no Mac e cerca de 25 s no runner do CI com o AddressSanitizer, que cada teste do renderizador 3D paga. O AGENTS.md pede que o trabalho pesado saia da thread do quadro, e um app trava na primeira cena 3D. A solução precisa medir onde vai o tempo e mudar o que for a causa, como ler o pacote fora da thread do quadro na preparação dos programas, ler só as variantes que um desenho pede, ou um formato do pacote que não precise de JSON e base64 para os módulos, que é mudança do compilador de shaders.

#### Acceptance criteria

- [ ] O tempo da primeira vista 3D está medido por etapa, no Mac, no Linux e num celular Android.
- [ ] A thread do quadro não lê nem decodifica o pacote inteiro, e o primeiro desenho 3D não trava o quadro.
- [ ] Um teste prova que a leitura sai da thread do quadro, e o tempo dos testes do renderizador 3D com os sanitizers cai.

#### Attachments

- None

### KB-430

- **Title:** O OpenGL ES do SwiftShader antigo não registra nenhum erro nos quadros do renderizador 3D
- **Status:** todo
- **Type:** bug
- **Priority:** high
- **Complexity:** 3

#### Description

Em 2026-12-04, no SwiftShader antigo (GLES 3.0 4.0.0.1) que o emulador do Android usa no CI, todo teste de GPU do renderizador 3D registra "OpenGL reported the error 0x0500 during the frame." (`GL_INVALID_ENUM`), no `main` `e1f99d682` e na branch da transparência, com a mesma contagem. Um erro do OpenGL é uma chamada que o dispositivo faz e que o driver recusa, então alguma coisa não acontece como o motor espera, e os testes passam sem tratar o erro. A causa tem de ser achada, como um enum que o GLES 3.0 não tem e o motor usa, e corrigida, e um teste de GPU tem de falhar quando um quadro registra um erro do OpenGL.

#### Acceptance criteria

- [ ] A chamada que gera o erro está achada, com o enum e a função.
- [ ] O dispositivo de OpenGL não faz mais essa chamada onde o GLES 3.0 não a aceita.
- [ ] Os testes de GPU falham quando um quadro registra um erro do OpenGL.

#### Attachments

- None

### KB-431

- **Title:** A GUI retida tem desenho, input e foco próprios, sem o Dear ImGui
- **Status:** doing
- **Type:** improvement
- **Priority:** critical
- **Complexity:** 10
- **Progress:** O estudo dos motores de referência terminou em 2026-12-07, com o desenho da GUI e um plano de 28 blocos fora do repositório: os blocos 1 a 17 tiram o Dear ImGui, os blocos 18 a 28 trazem os editores, os componentes de ferramentas e as vistas de mídia. O [KB-395](#kb-395) entrou neste cartão. Os blocos 1 (base no renderizador e nas fontes) e 12 (modelo de documento de texto e `haylen.text`) estão em andamento, e os blocos 2 a 11 seguem um atrás do outro depois que o bloco de correções do KB-449 ao KB-454 entrar no `main`.

#### Description

O `haylen.ui` é retido, mas o desenho, o hit test, o scroll, os IDs, o foco e as janelas das GUIs passam pelo Dear ImGui, e o SDK, o CMake e os headers públicos carregam essa dependência. A GUI passa a ter um backend próprio sobre o renderizador 2D, o texto e o input do motor: medida e arranjo por restrições, hit test sobre a mesma geometria do desenho, propagação e consumo de eventos com captura de ponteiro, gerenciador de foco com escopos, invalidação seletiva de layout e de desenho e redesenho só do que mudou, recorte aninhado e máscaras, e a árvore de acessibilidade a partir do mesmo layout. Continuam e passam para o backend novo o que já existe: componentes, temas, estados visuais (hover, pressed, focused, disabled, selected), animações e transições, gradientes, sombras, bordas e transparências, nine-slice, SVG, fontes e ícones, localização com plurais, navegação, apresentações, mensagens, owners, a montagem por tabelas e JSON e o hot reload. Entram como capacidades gerais: componentes reutilizáveis e templates, data binding opcional, componentes personalizados com desenho próprio em C++ e Lua, registro de componentes e de renderizadores por plugins, GUI sobre texturas e superfícies de objetos 3D e no espaço 3D, GUI nas saídas de outras telas, hot reload de interfaces e temas sem perder foco, rolagem e seleção, e ferramentas de inspeção e depuração visual da árvore, do layout, do recorte, do foco e dos eventos. O ImGui sai do núcleo, do SDK e dos binários. A arquitetura de plugins C++ tem de permitir que um plugin traga uma GUI imediata como o Dear ImGui para quem quiser, sem mudar a GUI do motor, mas o repositório não cria esse plugin. As janelas de depuração do motor passam a usar a GUI própria. Plataformas: tudo vale em todas; várias janelas existem só nos desktops, e nos celulares, TVs e na web a GUI vai para as saídas de `platform::Outputs`, como hoje.

Em 2026-12-07 o dono pediu que a UI inteira seja resolvida de uma vez: a GUI própria sem o Dear ImGui junto com os editores de texto e de código (KB-432), os defeitos de uso como editor (KB-435) e os componentes de ferramentas e vistas de mídia (KB-437), partindo de como os motores de referência e os bons projetos abertos resolvem UI, GUI e editor (nós de controle com contêineres de layout, tema, foco, propagação de input, servidor de texto, editores de texto e código, árvores, listas, menus e o próprio editor feito com a GUI do motor), e levando isso mais longe. O primeiro passo é um estudo desses projetos com o desenho da GUI nova e o plano de blocos, guardado fora do repositório, que não cita outros motores. Depois a implementação segue em blocos, com as capacidades atuais de `haylen.ui` preservadas: navegação, apresentações, mensagens, rolagem com inércia, campos com o texto nativo de cada plataforma, acessibilidade, tema, janelas de depuração e quadro repetido sem alocação.

Em 2026-12-07 o dono subiu a meta: a GUI nova não é uma troca que faz o mesmo, é uma camada própria do motor que controla e estiliza cada detalhe (cada borda, cor, raio, tamanho, margem, preenchimento, sombra e elevação), controla controles nativos ([KB-459](#kb-459)) e resolve os problemas de UI que ferramentas multiplataforma têm, para ficar melhor que qualquer ferramenta existente em todas as plataformas. Por isso o desenho passa por uma pesquisa mais funda, com toolkits de UI além dos motores, antes dos blocos.

#### Acceptance criteria

- [ ] Nenhum header, símbolo, alvo do CMake ou patch do Dear ImGui fica no núcleo, no SDK ou nos binários padrão, e a Haylen compila sem essa dependência.
- [ ] Todos os componentes de `haylen.ui` e as janelas de depuração funcionam no backend próprio em todas as plataformas, com testes de UI, de GPU e de alocação zero no quadro repetido.
- [ ] Um teste de extensão prova que um plugin C++ registra componentes e renderizadores próprios e uma GUI imediata pela interface pública.
- [ ] O AGENTS.md e a documentação descrevem a GUI nova, com exemplos de cada componente.

#### Attachments

- None

### KB-432

- **Title:** Componentes de edição de texto e de código na GUI do motor
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 8

#### Description

O motor oferece, como componentes da GUI, um editor de texto e um editor de código sobre o mesmo modelo de documento, separado da vista: toque ou clique posiciona o cursor e já edita, seleção por mouse, toque e teclado, seleção retangular, área de transferência, IME, desfazer por transações, atualização incremental, linhas virtualizadas, documentos grandes, e cursor, seleção, rolagem e histórico guardados por documento. O editor de código acrescenta gutter com números de linha e marcadores, dobra de regiões, realce por um destacador genérico que lê regras de dados (palavras-chave, cadeias, comentários, números), casamento de parênteses, minimapa, comparação de dois documentos, decorações para dicas embutidas e diagnósticos, e provedores assíncronos de sugestões e de ações de código. Um provedor de linguagem pode vir de um plugin, como um cliente de Language Server Protocol ou um parser, e o núcleo não depende de nenhum. O Language Server Protocol precisa de um servidor: nos desktops pode ser um processo, e no iOS, no tvOS e na web, que não abrem processos, só um servidor remoto. Um editor de texto rico, com estilos por trecho, entra no mesmo modelo. No tvOS a edição de textos longos não é um uso suportado. Depende do KB-431.

#### Acceptance criteria

- [ ] Os componentes existem em C++ e em Lua com testes de núcleo, Lua e UI, incluindo IME, emoji, texto bidirecional, seleção retangular e documentos grandes.
- [ ] Um teste do projeto de testes monta um editor de Lua com o destacador genérico, a dobra e as sugestões, e um editor de texto rico.

#### Attachments

- None

### KB-433

- **Title:** Vários motores no mesmo processo, com um app rodando dentro de outro
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 9

#### Description

Hoje um processo roda um motor por vez. Um editor que roda o app que edita precisa de um runtime incorporado: cada app filho com o seu motor, estado Lua, pacote, configuração, serviços, jobs e armazenamento, sobre um host virtual com tamanho, densidade, área segura e ciclo de vida próprios; todos dividindo um dispositivo de GPU, com cada filho desenhando numa textura; um árbitro do processo para o áudio, o input físico, o IME, a área de transferência e os serviços globais; e uma API `haylen.runtime` em C++ e Lua para criar, iniciar, pausar, reiniciar, recarregar, capturar e destruir, com eventos de log, erro e estado. Cada runtime tem o seu orçamento de CPU, GPU e memória, o orçamento de execução do Lua vale sempre para um filho, também fora do desenvolvimento, para que um laço infinito pare só ele, e os estados globais do processo que impedem várias instâncias são removidos ou passam a ser por runtime, inclusive nos plugins, que ganham ciclo de vida por instância. Os runtimes trocam mensagens e eventos por uma API explícita, e dividem recursos só por ela. O sistema de arquivos e os serviços nativos ficam separados por runtime, e a perda do dispositivo de GPU recria os recursos de todos. Pedidos de tela cheia, saída, orientação e cursor do filho valem só para a superfície dele. Um erro de Lua, um `quit` ou o limite de tempo do filho não afeta o host, e um crash nativo ou falta de memória derruba o processo, o que fica documentado. Viável no desktop, no Android, no iPhone e iPad, no Catalyst, no visionOS e na web, onde o dispositivo único é obrigatório porque o WebGL2 não divide texturas entre contextos. O `haylen.launch` continua sendo a troca do app. Depende das regras do AGENTS.md sobre um motor por processo, que mudam juntas.

#### Acceptance criteria

- [ ] Dois ou mais motores rodam no mesmo processo em todas as plataformas suportadas, com testes de ciclo de vida, de isolamento de erros e de destruição sem vazamento.
- [ ] O filho desenha numa textura sem cópia pela CPU, com 2D, 3D, GUI e a tela de erro.
- [ ] O AGENTS.md e a documentação descrevem o runtime incorporado e os seus limites por plataforma.

#### Attachments

- None

### KB-434

- **Title:** A vista de runtime mostra o app filho e entrega a ele o input
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 6

#### Description

Um componente `runtimeView` mostra a textura de um runtime incorporado com encaixe, recorte e alinhamento e entrega a ele mouse, roda, toque com vários dedos, teclado, texto com IME, gamepad, controle remoto e caneta, convertendo as coordenadas pela transformação da vista. O foco alterna entre o editor e o app, os toques e teclas pressionados são soltos ao trocar de foco, pausar ou destruir, e um evento nunca chega aos dois ao mesmo tempo. Inclui a vista em tela cheia dentro do app no celular, com voltar e parar controlados pelo host. Depende do KB-433.

#### Acceptance criteria

- [ ] Testes de UI em desktop, Android e iOS provam o input do app filho pela vista e a troca de foco.
- [ ] Captura por runtime para ferramentas de desenvolvimento, sem ler o quadro do editor.

#### Attachments

- None

### KB-435

- **Title:** A GUI aguenta o uso de um editor no celular e no desktop
- **Status:** todo
- **Type:** bug
- **Priority:** high
- **Complexity:** 5

#### Description

Defeitos e lacunas da GUI que um editor revela: a área de texto com várias linhas às vezes não começa a editar no toque ou perde o foco; popups e menus se posicionam pela âncora sem limitar a largura e a altura à área útil, e as linhas do `PopupList` ficam baixas para o toque; o layout precisa de contrato e testes para recorte, área segura, rolagem aninhada, teclado virtual e modais em telas pequenas; e faltam painéis divididos redimensionáveis por arraste e toque, com tamanhos mínimos e modo de painel único em telas compactas. Cada defeito tem de ser reproduzido antes de corrigir.

#### Acceptance criteria

- [ ] Cada defeito tem um teste de UI que falha antes da correção.
- [ ] Os painéis divididos existem em C++ e Lua com testes.

#### Attachments

- None

### KB-436

- **Title:** O hot reload informa o resultado real de cada revisão
- **Status:** todo
- **Type:** improvement
- **Priority:** medium
- **Complexity:** 4

#### Description

Uma falha num módulo não impede os outros módulos do mesmo salvamento de recarregar, então uma revisão pode ficar aplicada em parte. O reload passa a responder por revisão do pacote, com o resultado de cada arquivo e um estado geral (aplicada, sem mudança, recusada, parcial ou pede reinício), valida o pacote, a sequência e o runtime de destino, ignora respostas de gerações antigas e diz quando uma mudança de manifesto, autoload ou plugin pede reinício. Vale para o runtime local e para o incorporado.

#### Acceptance criteria

- [ ] Testes de reload com falha parcial, revisão antiga e mudança que pede reinício.
- [ ] A documentação do hot reload descreve os estados.

#### Attachments

- None

### KB-437

- **Title:** Componentes de ferramentas e vistas de mídia na GUI
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 8

#### Description

Componentes gerais que um editor e muitos apps usam, em C++ e em Lua, sobre a GUI própria: inspetor de propriedades ligado ao `core::TypeRegistry`, paleta de comandos, grade de dados com ordenação, filtro e colunas redimensionáveis, tabela em árvore, linha do tempo, gráficos interativos, seletor de data e hora, contêineres com arrastar e soltar, e vistas de mídia que mostram com o próprio motor uma imagem, uma textura ou um render target, um som com a sua forma de onda, um vídeo e um modelo glTF com câmera orbital, para pré-visualizar um arquivo ao tocar nele. O joystick virtual e os controles de toque que já existem passam para a GUI própria. Depende do KB-431.

#### Acceptance criteria

- [ ] Cada componente tem testes de núcleo, Lua e UI e um teste no projeto de testes.
- [ ] As vistas de mídia mostram imagem, som, vídeo e glTF em todas as plataformas.

#### Attachments

- None

### KB-438

- **Title:** Ferramentas de desenvolvimento para GUI e runtimes incorporados
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7

#### Description

Ferramentas gerais de desenvolvimento: runtimes incorporados no host headless, gravação e reprodução de input por runtime, comparação automática de capturas com imagens de referência e tolerância, inspeção remota da árvore da GUI pela sessão de desenvolvimento, detecção de vazamento de recursos da GPU, do áudio, do Lua e dos owners ao fechar um runtime, e testes de estresse com muitos runtimes e muitas GUIs. Já existem e passam a valer por runtime: a simulação de dispositivos, resoluções, densidades, áreas seguras e dobras, os testes de UI, a captura de quadros da GPU (sem navegador, que não oferece captura) e os fuzzers.

#### Acceptance criteria

- [ ] Cada ferramenta tem testes e documentação, com comandos de `haylen` quando for o caso.
- [ ] Um teste grava e reproduz o input de um runtime incorporado e compara a captura com a referência.

#### Attachments

- None

### KB-439

- **Title:** Módulos do motor que se desligam no CMake e que um app escolhe
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 8

#### Description

Pedido do dono em 2026-12-05: o CMake tem de permitir desligar partes do motor, como o Lua, o 3D, a física 2D, a física 3D e outras. Hoje só o Lua é uma biblioteca separada (`haylen::lua`), que um app em C++ deixa de fora, e `plugins::BuiltInPlugins` registra todos os outros subsistemas, então todo app carrega o 3D, as duas físicas, a navegação, o áudio, o vídeo e o resto. A solução: cada subsistema opcional vira um módulo com a sua biblioteca, o seu plugin e o seu módulo Lua, ligado por uma opção do CMake (`HAYLEN_MODULE_<NOME>`) para quem compila o motor, como um consumidor por `add_subdirectory` ou um port. O SDK traz todos os módulos como bibliotecas separadas, e um app escolhe os seus em `haylen.json`, com o mesmo padrão que o KB-069 usa para `graphics3d.features`: sem a chave o app leva todos, e com a lista leva só os módulos dela e os módulos de que eles dependem. O núcleo (janela, render 2D, texto, input, áudio, arquivos, rede, ciclo de vida, plugins) fica sempre. O registro dos plugins passa a seguir os módulos ligados, e um app que chama um módulo desligado recebe um erro que nomeia o módulo e a chave a adicionar, em C++ e em Lua. A regra de camadas que já existe (2D e 3D não dependem um do outro, o renderizador 3D não depende de física) é o que torna isso possível, e os testes de isolamento passam a valer também para os módulos.

#### Acceptance criteria

- [ ] Cada módulo opcional compila e liga sozinho e desligado, e o CI compila um motor mínimo (só o núcleo) e um completo.
- [ ] Um app que declara poucos módulos fica menor, medido por alvo, e um app que usa um módulo não declarado falha com a frase que nomeia a chave.
- [ ] O `haylen project inspect` mostra os módulos do app, e o AGENTS.md e a documentação descrevem os módulos, as opções do CMake e a chave do `haylen.json`.

#### Attachments

- None

### KB-440

- **Title:** Refazer o painel de carro interativo conforme a referência
- **Status:** done
- **Type:** feature
- **Priority:** high
- **Complexity:** 7
- **Finished:** 2026-12-05
- **Progress:** O player macOS em Metal e o tour de acessibilidade verificam mapa, clima, mídia, telefone, viagem e configurações. Os testes de toque e rotação passam no iPhone 17e simulado.

#### Description

Reproduzir a composição visual da referência fornecida, com mostradores animados e controles funcionais de um painel elétrico simulado no sample Car Dashboard. A integração com o veículo fica para o ambiente embarcado.

#### Acceptance criteria

- [x] O player exibe a composição do painel de referência e os elementos mudam com a condução simulada.
- [x] Os controles do painel alteram a simulação ou abrem uma função utilizável.
- [x] O sample tem execução, controles e limites da simulação documentados e testados.

#### Attachments

- [Car Dashboard](samples/apps/car-dashboard/README.md)

### KB-441

- **Title:** Refinar a leitura e integrar as telas ao painel de carro
- **Status:** done
- **Type:** fix
- **Priority:** high
- **Complexity:** 6
- **Finished:** 2026-12-05
- **Progress:** As capturas no player Metal e no iPhone 17e mostram o painel e os cinco cabeçalhos. O tour de acessibilidade e os dois testes de toque e rotação passam.

#### Description

Revisar o sample Car Dashboard contra as imagens fornecidas. Corrigir posicionamento, contraste e escala dos instrumentos e integrar as telas de interação ao visual do cockpit.

#### Acceptance criteria

- [x] Os indicadores, ícones e controles do painel têm espaço e contraste nas capturas.
- [x] Rota, música, telefone, viagem e configurações usam telas do cockpit e mantêm suas funções.
- [x] O player e o iPhone simulado verificam os fluxos e o layout, com capturas revisadas.

- [x] A interface está em inglês e o cabeçalho usa a logo oficial da Haylen, com um ícone próprio em cada aba.

#### Attachments

- [Car Dashboard](samples/apps/car-dashboard/README.md)

### KB-442

- **Title:** A parte cinza da ferramenta do G3D-005 não pisca no modo com o mundo
- **Status:** todo
- **Type:** bug
- **Priority:** high
- **Complexity:** 3

#### Description

Em 2026-12-05 o dono viu no teste G3D-005 (First-person view), com a ferramenta no modo "With the world", em que ela é desenhada com o mundo e entra na parede, a parte cinza no canto da vista piscar enquanto o teste roda. O modo existe para mostrar a ferramenta entrando na parede, mas nenhuma superfície pode piscar: a causa tem de ser achada, como z-fighting entre faces quase no mesmo plano com a profundidade logarítmica ou invertida, o recorte de near e far da câmera, uma sombra que oscila com o balanço da câmera, ou o histórico do TAA ou dos efeitos de tela rejeitado a cada quadro. A plataforma e a API gráfica em que pisca têm de ser confirmadas, e o teste conferido em todas as APIs.

#### Acceptance criteria

- [ ] A causa está provada com capturas de quadros seguidos na plataforma em que pisca.
- [ ] A correção ataca a causa, e um teste de GPU falha antes dela, comparando quadros seguidos da mesma cena parada.
- [ ] As capturas antes e depois do G3D-005 estão conferidas em todas as APIs.

#### Attachments

- None

### KB-443

- **Title:** Refinar o Smart Home como painel de parede
- **Status:** done
- **Type:** fix
- **Priority:** high
- **Complexity:** 7
- **Finished:** 2026-12-05
- **Progress:** O player Metal e o iPhone 17e verificam o painel e suas telas. O tour verifica as cenas, as luzes, o clima, a segurança, a energia, os dispositivos e o áudio local.

#### Description

Usar as referências de painéis de parede para construir uma interface original em inglês, com alinhamento, contraste e ícones consistentes. Substituir a câmera desenhada pelos estados e eventos úteis da entrada e conferir os controles da casa simulada.

#### Acceptance criteria

- [x] O painel e as telas internas são conferidos em capturas com tamanhos de parede e de telefone.
- [x] As cenas, luzes, clima, segurança, energia e dispositivos funcionam pelo fluxo normal do app.
- [x] A interface remove a câmera desenhada e o README explica a simulação e os testes.

#### Attachments

- [Smart Home](samples/apps/smart-home/README.md)

### KB-444

- **Title:** A luz da iluminação global de tela do G3D-013 fica parada numa cena parada
- **Status:** todo
- **Type:** bug
- **Priority:** high
- **Complexity:** 4

#### Description

Em 2026-12-05 o dono viu a luz tremer no teste G3D-013 (Global illumination of the screen), a sala branca com uma parede vermelha e uma verde sob um spot. A luz rebatida de tela usa amostras com ruído que o histórico e o redutor de ruído compartilhado acumulam, então numa cena e câmera paradas a imagem tem de convergir e ficar parada, sem tremor; um tremor que fica mostra que o histórico é rejeitado ou reiniciado a cada quadro, que o ruído não muda de forma que a média converge, que o redutor de ruído espacial não basta, ou que algo da cena se move. A causa tem de ser achada na plataforma e na API em que treme, e os outros efeitos de tela (oclusão de ambiente, sombras de contato e reflexos) conferidos do mesmo jeito.

#### Acceptance criteria

- [ ] A causa está provada com capturas de quadros seguidos da cena parada.
- [ ] A correção ataca a causa, e um teste de GPU que compara quadros seguidos de uma cena parada falha antes dela, para cada efeito de tela.
- [ ] As capturas antes e depois do G3D-013 estão conferidas em todas as APIs.

#### Attachments

- None

### KB-445

- **Title:** Reconstruir o Smart Home com a composição do painel de referência
- **Status:** done
- **Type:** feature
- **Priority:** high
- **Complexity:** 8
- **Finished:** 2026-12-05
- **Progress:** As capturas no player Metal e no iPhone mostram a composição responsiva. O tour e os testes de toque e rotação passam.

#### Description

Reconstruir a UI do Smart Home a partir do painel de parede da referência. O painel combina navegação vertical por ícones, sala com iluminação urbana, barras de energia, clima e mídia no centro, termostato circular de duas cores e controles de dispositivos coloridos à direita. A leitura e os comandos funcionam em inglês com o modelo da casa simulada.

#### Acceptance criteria

- [x] As capturas em tamanho de painel mostram a composição, as barras coloridas, o termostato e os controles contrastados.
- [x] Cenas, navegação, energia, termostato, dispositivos e áudio respondem pelos controles da interface.
- [x] O painel é conferido em tela compacta e descrito no README do sample.

#### Attachments

- [Smart Home](samples/apps/smart-home/README.md)

### KB-446

- **Title:** Ler os contatos e acertos da física 2D de um passo em lote, numa chamada só
- **Status:** todo
- **Type:** improvement
- **Priority:** medium
- **Complexity:** 5

#### Description

Hoje cada contato, acerto e sensor da física 2D chega ao Lua como uma chamada de `world.onContactBegin`, `onContactEnd`, `onHit`, `onSensorBegin` ou `onSensorEnd`. Um jogo que escuta milhares de corpos, como um monte de 4000 caixas que conta as que caem ou toca um som por batida, paga uma chamada pela fronteira do Lua para cada evento de cada passo. A engine já lê os eventos de movimento do Box2D em lote para as transformações (`world:readTransforms`), roda o passo nas threads do job system e usa o Box2D 3.2.0. Falta o mesmo para os contatos: uma leitura em lote dos eventos do último passo, num buffer de floats ou numa lista reaproveitada, com os corpos, o ponto, a normal e a velocidade, que não aloca num passo que repete o anterior, em C++ e em Lua.

#### Acceptance criteria

- [ ] Uma API de C++ e de Lua lê os inícios e fins de contato, os acertos e os sensores de um passo numa chamada, sem alocar num quadro repetido, com testes que mostram isso com `test::AllocationTracker`.
- [ ] O benchmark de física compara os callbacks com a leitura em lote num monte de milhares de corpos com eventos ligados, e o guia de física diz quando usar cada um.
- [ ] O sample `samples/stress/many-bodies` ganha um contador de batidas lido em lote, e a referência `docs/lua-api/physics2d.md` documenta a API.

#### Attachments

- [Guia de física 2D](docs/2d/physics.md)

### KB-447

- **Title:** Carregar módulos WebAssembly compactados em hospedagem estática
- **Status:** done
- **Type:** fix
- **Priority:** high
- **Complexity:** 5
- **Finished:** 2026-12-05
- **Progress:** Os testes do backend e as execuções no navegador confirmam o carregamento do módulo original nos modos de página e Worker.

#### Description

Permitir que uma hospedagem estática sirva o módulo WebAssembly compactado em gzip como um arquivo comum. O navegador descompacta o módulo original e mantém o progresso do download e a inicialização do app.

#### Acceptance criteria

- [x] O carregamento dos módulos em gzip funciona no modo de página e no Worker.
- [x] O contrato do carregador e os tamanhos usados pela barra de progresso estão documentados e testados.

#### Attachments

- [Distribution](docs/tools/distribution.md)

### KB-448

- **Title:** O aviso de saída usa o tema do app que abriu o projeto
- **Status:** done
- **Finished:** 2026-12-06
- **Type:** feature
- **Priority:** high
- **Complexity:** 4
- **Progress:** A suíte do motor passou 3.872 testes no macOS, incluindo o contrato Lua do painel e os gestos de retorno. O Chromium confirmou o tema, o cancelamento com uma soltura antecipada e o retorno por Escape e por três toques sobre o ZIP público do Photo Social.

#### Description

O app que abre um projeto define o painel, o texto e a barra do aviso de retorno. O motor conserva os dados de apresentação enquanto o projeto roda e mantém a entrada de retorno sob seu controle. A revisão de tela também confere o tamanho efetivo dos projetos abertos e os recuos de sistema do Runner e do Photo Social.

#### Acceptance criteria

- [x] A configuração visual acompanha o lançamento em C++ e Lua.
- [x] O teste usa o aviso de retorno com as cores do Runner e confirma o retorno sem interferir no projeto aberto.
- [x] A área do aplicativo aberto foi conferida com o ZIP público do Photo Social e a documentação descreve a responsabilidade de cada layout.

### KB-449

- **Title:** O dedo que sai do círculo do joystick virtual passa a mover a câmera junto
- **Status:** doing
- **Type:** bug
- **Priority:** high
- **Complexity:** 5

#### Description

Em 2026-12-07 o dono viu no iPhone (web e app) que, ao segurar o joystick virtual (`touchStick` de `engine/src/ui/components/touch/TouchStick.cpp`) e arrastar o dedo para fora do círculo dele, o mesmo dedo passa a girar a câmera da cena enquanto ainda move o joystick, então os dois se mexem juntos. Um dedo que começou num controle de toque pertence só a esse controle até ser solto, como em todo jogo de celular: nem a área de jogo, nem os gestos de `haylen.input`, nem a câmera em órbita do harness, nem o mouse que o toque simula podem ver esse dedo. A causa tem de ser achada no caminho do dedo (a captura do toque pelo componente, a área de jogo, `input.touchAsMouse`, os gestos e o `OrbitView` do harness) e corrigida no motor, para todo controle de toque (stick, botões, pad).

#### Acceptance criteria

- [ ] Um dedo que pressiona um controle de toque fica com ele até ser solto, em qualquer ponto da tela, e nada mais o recebe, provado por um teste de C++ e um de Lua que arrastam o dedo para fora do controle.
- [ ] Um segundo dedo fora do controle continua girando a câmera enquanto o primeiro move o joystick.
- [ ] Os testes de toque do projeto de testes (`interface`, `graphics-3d`, `physics-3d`) foram conferidos no simulador do iOS, no emulador do Android e no navegador.
- [ ] O guia `docs/ui/` e a referência de `haylen.ui` dizem que o dedo pertence ao controle até soltar.

#### Attachments

- None

### KB-450

- **Title:** Voltar a um app de paisagem em retrato derruba o app com o erro do viewport da câmera
- **Status:** doing
- **Type:** bug
- **Priority:** high
- **Complexity:** 5

#### Description

Em 2026-12-07 o dono saiu do navegador (e do app) com o projeto de testes em paisagem, voltou com o aparelho em retrato e viu a tela de erro "The viewport and the scissor of a camera must be parts of its destination, from 0 to 1 on each axis, with a width and a height above 0." em `source/harness/orbit-view.lua:279`, chamada de `physics-3d/physics-view.lua:381`. O harness calcula o viewport de cada painel a partir de `viewport.visibleRect()` e do retângulo do palco, que na volta em retrato (com a tela de girar) ficam fora um do outro. A investigação decide no motor o contrato certo para um viewport que sai em parte do destino (um painel rolado ou meio fora da tela recorta pelo scissor, sem mudar a projeção, que é o que as APIs gráficas aceitam) e o que `visibleRect` e o palco valem enquanto a tela de girar cobre o app, e corrige na raiz, sem clamp que esconda valor errado. Um teste do motor reproduz a volta em retrato de um app de paisagem e falha antes.

#### Acceptance criteria

- [ ] A causa está provada, e o app de paisagem volta de segundo plano em retrato e em paisagem sem erro na web, no iOS e no Android.
- [ ] O contrato do viewport e do scissor de `Camera3D` (e de `Camera2D` se valer o mesmo) está decidido, implementado e documentado em `docs/3d/cameras.md` e na referência de `haylen.graphics3d`.
- [ ] Um teste de C++ ou Lua reproduz a troca de orientação com a tela de girar e falha sem a correção.

#### Attachments

- None

### KB-451

- **Title:** Copiar o relatório da tela de erro na web responde "Copy refused"
- **Status:** doing
- **Type:** bug
- **Priority:** high
- **Complexity:** 5

#### Description

Em 2026-12-07 o dono tocou em "Copy report" na tela de erro da versão web (iPhone) e recebeu "Copy refused". O navegador só deixa escrever na área de transferência dentro de um gesto da pessoa (ativação transitória), e o motor trata o toque no quadro seguinte, fora do gesto, principalmente no Safari e no modo Worker. A investigação mede o que cada navegador exige (Safari, Chrome, Firefox, modo da página e modo Worker) e corrige na raiz para toda escrita de `haylen.clipboard` e para a tela de erro, pelo caminho que a plataforma oferece, como a escrita feita pelo lado da página dentro do próprio evento do gesto. Se algum navegador não permitir de jeito nenhum, o trabalho para e o dono decide, com as opções.

#### Acceptance criteria

- [ ] Copiar o relatório da tela de erro funciona no Safari do iOS, no Chrome e no Firefox, nos modos da página e do Worker, provado pelas verificações de navegador.
- [ ] `clipboard.setText` de um app web chamado a partir de um toque ou clique funciona do mesmo jeito, e `docs/platform/` e a referência de `haylen.clipboard` dizem quando a web aceita a escrita.

#### Attachments

- None

### KB-452

- **Title:** Desenhar de novo o ícone de girar a tela com um SVG bem feito
- **Status:** doing
- **Type:** improvement
- **Priority:** medium
- **Complexity:** 3

#### Description

Em 2026-12-07 o dono achou mal feito o ícone da tela de girar ("Turn your device to landscape."): a seta curva solta ao lado do retângulo do aparelho. O ícone aparece na web (`engine/platform/web/haylen-splash.js` e o CSS), no Android (`HaylenTurnScreen.java`) e nas plataformas da Apple (`AppleTurnScreen.mm`). Ele ganha um desenho único e bem feito, um aparelho com a seta de rotação em volta, desenhado em SVG para a web e com o mesmo traço nas outras plataformas, nas duas orientações (girar para paisagem e para retrato).

#### Acceptance criteria

- [ ] O mesmo ícone novo aparece na web, no Android e nas plataformas da Apple, nas duas orientações, conferido em capturas antes e depois.
- [ ] As capturas foram copiadas para a pasta de capturas do iCloud do dono.

#### Attachments

- None

### KB-453

- **Title:** A página web não deixa o navegador dar zoom, selecionar texto nem roubar gestos do app
- **Status:** doing
- **Type:** bug
- **Priority:** high
- **Complexity:** 4

#### Description

Em 2026-12-07 o dono viu no iPhone que dois toques seguidos na versão web dão zoom na página. O Safari do iOS ignora `user-scalable=no` desde o iOS 10, então a página precisa tirar por padrão tudo o que um jogo web tira para o navegador não interferir: o zoom de dois toques e de pinça (`touch-action` em `html`, `body` e em todo elemento da página, e os eventos `gesturestart` do Safari), a seleção de texto e o menu de toque longo (`user-select`, `-webkit-touch-callout`), o menu de contexto, o realce de toque (`-webkit-tap-highlight-color`), o puxar para atualizar e a rolagem elástica (`overscroll-behavior`), e o arrastar de imagens. Vale para a página do backend web, para o shell dos apps CMake e para o splash, e a página de erro e os campos de texto nativos continuam funcionando.

#### Acceptance criteria

- [ ] Dois toques, pinça, toque longo e arrastar na página não dão zoom, não selecionam nem abrem menus no Safari do iOS e no Chrome do Android, conferido no simulador do iOS e no emulador do Android.
- [ ] Os campos de texto do app e a cópia da tela de erro continuam funcionando.
- [ ] `docs/tools/distribution.md` lista o que a página tira do navegador e por quê.

#### Attachments

- None

### KB-454

- **Title:** O comando haylen serve toma a pasta atual quando não recebe pasta
- **Status:** doing
- **Type:** improvement
- **Priority:** low
- **Complexity:** 2

#### Description

Em 2026-12-07 o dono pediu que `haylen app run` não precise do ponto final, como os outros comandos. Os comandos de app já tomam a pasta atual (`Arguments.add_app`), mas a documentação do Runner ainda escreve `haylen app run .`, e `haylen serve <folder>` ainda exige a pasta. O `serve` passa a tomar a pasta atual sem argumento, e todo exemplo do repositório, das docs, do site e do Runner deixa de escrever o ponto.

#### Acceptance criteria

- [ ] `haylen serve` sem pasta serve a pasta atual, com teste de pytest.
- [ ] Nenhum exemplo de comando no repositório, no Runner ou no site escreve `.` como pasta do app, e `docs/reference/commands.md` mostra a pasta como opcional.

#### Attachments

- None

### KB-455

- **Title:** Abrir projetos no Runner por links haylen-runner://open/url e open/path
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5

#### Description

Em 2026-12-07 o dono pediu links do Runner que abrem um projeto: `haylen-runner://open/url/<url>` para um pacote num endereço, e `haylen-runner://open/path/<caminho>` para um caminho local, com o endereço ou o caminho codificado no link. O código do Runner confere se o caminho é uma pasta de app (com `haylen.json`) ou um arquivo de pacote `.zip` e abre do jeito certo, como o dono pediu em 2026-12-07 no lugar das formas `folder` e `file`. O Runner já recebe links por `linkOpened` e registra o esquema em todas as plataformas. O trabalho é do repositório do Runner: rotas dos links, mensagens de erro claras para link inválido, testes e o README com cada forma do link e exemplos.

#### Acceptance criteria

- [ ] Cada forma de link abre o projeto certo no iOS, no Android, no macOS, no Windows, no Linux e na web onde a plataforma permite, com testes do Runner.
- [ ] Link malformado, caminho que não existe ou que não é pasta de app nem pacote mostra uma mensagem clara e não abre nada.
- [ ] O README do Runner documenta cada forma com exemplos.

#### Attachments

- None

### KB-456

- **Title:** Botão para copiar a URL do zip de cada exemplo do playground do site
- **Status:** doing
- **Type:** feature
- **Priority:** medium
- **Complexity:** 2

#### Description

Em 2026-12-07 o dono pediu, no site (`workspaces/node/haylen-site`), um botão nos exemplos do playground que copia a URL do zip do exemplo, para abrir o exemplo no Runner ou em outro lugar. Só isso: o botão, a cópia com retorno visual, os testes do site e a publicação.

#### Acceptance criteria

- [ ] Cada exemplo do playground tem o botão, que copia a URL do zip e mostra que copiou, testado no site.
- [ ] O site está publicado com a mudança.

#### Attachments

- None

### KB-457

- **Title:** Completar a publicação do Runner no iOS, no tvOS e no Android com screenshots de marketing
- **Status:** doing
- **Type:** task
- **Priority:** high
- **Complexity:** 6

#### Description

Em 2026-12-07 o dono pediu para continuar a publicação do Runner, que já está nas lojas mas incompleta. Faltam pelo menos duas screenshots por tipo de aparelho exigido (iPhone, iPad, Apple TV e Android), feitas a partir de telas reais do app e compostas para marketing, com fundo, moldura do aparelho e título curto que dizem o que o Runner faz, no estilo de arte do projeto. Faltam também o subtítulo, a distribuição em todos os países, a categoria e a subcategoria na App Store (iOS e tvOS) e no Google Play, e a revisão completa das duas lojas (textos, classificações, privacidade, preços e o que mais bloquear o envio). O trabalho usa as APIs das lojas (App Store Connect API e Google Play Developer API) com as credenciais do dono, sem expor nenhuma chave, e o que só o console faz fica listado para o dono.

#### Acceptance criteria

- [ ] Cada loja tem pelo menos duas screenshots de marketing para cada tamanho exigido, conferidas antes de enviar.
- [ ] Subtítulo, países, categoria e subcategoria estão preenchidos na App Store (iOS e tvOS) e no Google Play.
- [ ] A revisão das lojas lista o que falta, e o que dá para enviar está enviado.
- [ ] Um build novo do Runner, com o `build` do `haylen.json` aumentado e as correções do Runner (os links do KB-455), está enviado para revisão na App Store (iOS e tvOS) e no Google Play, junto com os dados e as screenshots, como o dono pediu em 2026-12-07.

#### Attachments

- None

### KB-458

- **Title:** Refazer os testes de 3D do projeto de testes como demos interativas que mostram cada recurso
- **Status:** todo
- **Type:** epic
- **Priority:** high
- **Complexity:** 9

#### Description

Em 2026-12-07 o dono disse que os testes de 3D (`graphics-3d` e `physics-3d` do projeto de testes) estão sem pé nem cabeça: quase não dá para fazer nada, têm poucas interações e não mostram na prática o recurso ao mesmo tempo em que são teste e exemplo de código. Cada teste passa a ser uma pequena cena com propósito claro, em que a pessoa mexe no recurso (arrasta, liga e desliga, troca valores, joga objetos, anda com a câmera) com toque, mouse, teclado, gamepad e controle de TV, vê o efeito na hora, e o cartão de código mostra as chamadas reais do que está na tela. O trabalho revisa os 40 testes, junta ou separa o que fizer sentido, mantém os códigos dos testes e segue as regras do projeto de testes do `AGENTS.md`.

#### Acceptance criteria

- [ ] Cada teste de `graphics-3d` e `physics-3d` tem uma interação que demonstra o recurso e um cartão de código que corresponde ao que está na tela.
- [ ] Os testes rodam no player headless, no simulador do iOS, no emulador do Android e no navegador, com capturas antes e depois conferidas e copiadas para o iCloud.
- [ ] `samples/tests/README.md` descreve cada teste de novo.

#### Attachments

- None

### KB-459

- **Title:** Controles nativos dentro da GUI do motor, com layout, recorte, ordem e input
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 9

#### Description

Em 2026-12-07 o dono pediu que a GUI nova controle também controles nativos de cada plataforma, como o Flutter faz com as suas vistas de plataforma, para que um plugin mostre uma vista nativa dentro da GUI do app: o anúncio nativo e o banner de um plugin de anúncios, um mapa, uma página web, a câmera ou um player do sistema. A vista nativa ocupa o retângulo de um nó da GUI, segue o layout, a rolagem, o recorte, a transparência e a ordem das camadas (a GUI desenha por cima e por baixo dela), recebe o toque, o foco e a acessibilidade pelo caminho certo, e funciona no iOS, iPadOS, tvOS, visionOS, Mac Catalyst, macOS, Android (com a composição que cada versão permite), web (elemento do DOM acima do canvas), Windows e Linux, ou a documentação diz exatamente onde não dá e por quê. A interface é pública, em C++ e em Lua, para plugins, e o plugin de demonstração do projeto de testes mostra uma vista nativa de cada plataforma dentro de uma lista que rola.

Decisão do dono em 2026-12-07: os limites de cada plataforma ficam como lacunas documentadas, com a API respondendo `unsupported` e o motivo onde um modo não funciona (Android 8.1 a 13 com um quadro de atraso ou sem GUI por cima, Windows com Vulkan e OpenGL sem GUI por cima, Linux só com vídeo e câmera em textura, web com WebGL2 sem GUI entre camadas), e o Android 14 e posteriores apresentam por `SurfaceControl` enquanto há vistas nativas na tela, para ficarem no mesmo quadro da GUI.

#### Acceptance criteria

- [ ] Uma vista nativa de um plugin segue o nó da GUI no layout, na rolagem, no recorte e nas camadas em todas as plataformas que permitem, com testes de UI em cada uma.
- [ ] Toque, foco, teclado e leitores de tela chegam à vista nativa e voltam para a GUI do jeito certo.
- [ ] A interface de plugins, o guia e a referência descrevem como um plugin mostra uma vista nativa, com um exemplo completo.

#### Attachments

- None

### KB-460

- **Title:** Revisar todos os testes e tirar os inúteis, repetidos e que não testam nada de verdade
- **Status:** todo
- **Type:** chore
- **Priority:** high
- **Complexity:** 7

#### Description

Em 2026-12-07 o dono pediu que os testes fiquem só com o que faz sentido: sair os testes inúteis que só embolam, os que não testam nada de verdade, os repetidos e os desnecessários, nos testes de C++ do núcleo (`engine/tests`), nos de Lua (`engine/lua/tests`), no pytest da ferramenta (`tools/tests`), nos testes de UI dos apps e no projeto de testes. Um teste fica quando prova um comportamento que importa e que nenhum outro já prova, como o `AGENTS.md` pede. A revisão mede a cobertura antes e depois (`haylen engine coverage`), para que nada que só um teste cobria fique descoberto, junta testes que repetem a mesma coisa com valores diferentes em testes de tabela, e nunca afrouxa um teste para passar. O tempo de `haylen test` e do pytest cai e fica registrado.

#### Acceptance criteria

- [ ] Cada teste removido ou juntado tem o motivo registrado na revisão, e a cobertura do motor não cai em nenhuma linha que só ele cobria.
- [ ] O tempo de `haylen test`, do pytest e do CI está medido antes e depois.
- [ ] O `AGENTS.md` e `docs/tools/testing.md` dizem o que um teste precisa provar para existir.

#### Attachments

- None

### KB-461

- **Title:** Os samples de stress viram uma categoria do projeto de testes, e os samples ficam organizados
- **Status:** todo
- **Type:** refactor
- **Priority:** medium
- **Complexity:** 6

#### Description

Em 2026-12-07 o dono perguntou por que os samples de stress (`samples/stress/many-sprites`, `many-bodies`, `streamed-map` e `busy-interface`) ficam separados do projeto de testes, que deve testar e demonstrar todos os recursos do motor. Eles viram uma categoria do projeto de testes, com código de teste, cartão de código, o mesmo harness, as leituras de tempo de quadro e contagens e o tour do player headless que o CI roda, e as medidas de `docs/2d/physics.md` e dos outros guias apontam para os testes novos. O dono confirmou em 2026-12-07 que eles vão para junto dos outros testes, e que o `busy-interface` é útil para ver a velocidade de troca de dados e de desenho de muitos componentes diferentes, então ele continua medindo isso no teste novo, com a leitura de quantos componentes mudam e quanto tempo a UI leva em cada quadro. A revisão olha também a organização geral de `samples/` (jogos, apps, C++) e do projeto de testes, e o `AGENTS.md` descreve a organização nova.

#### Acceptance criteria

- [ ] Os quatro samples de stress estão no projeto de testes como uma categoria, rodam em todas as plataformas e no player headless, e a pasta `samples/stress` não existe mais.
- [ ] Docs, README, `AGENTS.md` e ferramentas não citam mais os caminhos antigos.
- [ ] As medidas dos guias foram refeitas com os testes novos.

#### Attachments

- None

### KB-462

- **Title:** Efeitos 3D de tela e de lente escritos num shader, a partir do Lua
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 6

#### Description

Em 2026-12-07 o dono perguntou como uma pessoa acrescenta efeitos como o bloom. Em C++, um plugin implementa `graphics3d::PostEffect3D` (efeitos de lente, depois do antialiasing) ou `graphics3d::ViewEffect3D` (efeitos de tela, antes da luz) e registra com `Renderer3D::addPostEffect` ou `addEffect`, com o mesmo acesso dos efeitos embutidos. No 2D, o `postProcess` de um canvas já aceita `materials` com shaders do app. Mas no Lua, `graphics3d.addPostEffect` e `addEffect` só aceitam os efeitos embutidos (bloom, reflexos de lente, raios de luz, oclusão de ambiente e os outros), então um app em Lua não escreve um efeito 3D próprio, o que quebra a regra de que tudo do C++ chega ao Lua. O trabalho acrescenta um efeito de lente e um efeito de tela feitos de um arquivo `.shader` do app, com parâmetros que o Lua muda e que as tweens animam, que leem a luz, a profundidade, as normais e o movimento da vista pelas funções de `haylen/view3d.glsl`, com passes em imagens menores para efeitos como o bloom, e um exemplo no projeto de testes que escreve um efeito próprio (por exemplo um contorno ou uma neblina de altura) com o cartão de código.

#### Acceptance criteria

- [ ] Um app em Lua acrescenta um efeito de lente e um efeito de tela escritos num `.shader`, com parâmetros, em todas as APIs gráficas, com testes de núcleo, de Lua e de GPU.
- [ ] O guia de renderização 3D e a referência de `haylen.graphics3d` mostram como escrever um efeito próprio, em Lua e em C++, com exemplos completos.
- [ ] Um teste do projeto de testes demonstra um efeito próprio com controles e o cartão de código.

#### Attachments

- None

### KB-463

- **Title:** Áudio procedural a partir do Lua
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 4

#### Description

A auditoria de 2026-12-07 do que o C++ faz e o Lua não alcança achou esta lacuna, depois que o dono pediu que todo poder da engine chegue ao Lua e às linguagens de binding que vierem.

Em C++, um app cria um `platform::AudioStream` e o toca com `Mixer::play`, empurrando amostras de um sintetizador, de um emulador ou de música gerada. No Lua, `handle:audioStream(name)` só alcança os streams que um plugin nativo abre, então um app em Lua não toca som gerado sem parar. O trabalho acrescenta `audio.newStream{sampleRate, channels, capacity}`, que toca como uma voz com bus, efeitos e posição, e `stream:push(buffer)`, que recebe um `FloatBuffer` ou um data view uma vez por quadro sem chamada por amostra, com as estatísticas de falta de amostras que o stream já tem. Testes de Lua, uma página de referência em `audio.md` e um teste do projeto de testes com um sintetizador simples e o cartão de código.

#### Acceptance criteria

- [ ] O que a descrição pede existe em C++ e em Lua, com testes de núcleo e de Lua que provam o comportamento, e sem chamada por item atravessando a fronteira do Lua nos caminhos quentes.
- [ ] A referência e o guia do módulo mostram o recurso com exemplos completos, e um teste do projeto de testes o demonstra onde fizer sentido.

#### Attachments

- None

### KB-464

- **Title:** Efeitos de antialiasing 3D escritos num shader, junto do KB-462
- **Status:** todo
- **Type:** feature
- **Priority:** low
- **Complexity:** 3

#### Description

A auditoria de 2026-12-07 do que o C++ faz e o Lua não alcança achou esta lacuna, depois que o dono pediu que todo poder da engine chegue ao Lua e às linguagens de binding que vierem.

O [KB-462](#kb-462) cobre os efeitos de lente e de tela. O `Renderer3D::addAntialiasing` também aceita, em C++, um `graphics3d::Antialiasing3D` próprio, enquanto `graphics3d.addAntialiasing` em Lua só aceita o TAA, o FXAA e o SMAA embutidos (`ViewEffect3DBinding::checkAntialiasing`). O trabalho dá ao Lua um método de antialiasing feito de um `.shader`, com a sequência de jitter como uma lista de deslocamentos e as entradas de movimento e histórico, e dá ao Lua o `Denoiser3D` e os pacotes de `Shaders3D` que os efeitos próprios do [KB-462](#kb-462) usam.

#### Acceptance criteria

- [ ] O que a descrição pede existe em C++ e em Lua, com testes de núcleo e de Lua que provam o comportamento, e sem chamada por item atravessando a fronteira do Lua nos caminhos quentes.
- [ ] A referência e o guia do módulo mostram o recurso com exemplos completos, e um teste do projeto de testes o demonstra onde fizer sentido.

#### Attachments

- None

### KB-465

- **Title:** Desenho próprio e acessibilidade do que o app desenha, numa GUI, a partir do Lua
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 6
- **Dependencies:** [KB-431](#kb-431) e [KB-402](#kb-402).

#### Description

A auditoria de 2026-12-07 do que o C++ faz e o Lua não alcança achou esta lacuna, depois que o dono pediu que todo poder da engine chegue ao Lua e às linguagens de binding que vierem.

O [KB-402](#kb-402) traz `ui.registerComponent`. Falta o desenho: em C++, um componente desenha pelo `ui::Backend::addRenderCallback`, `addShape` e `addText`, no lugar e na ordem do nó, com o recorte das áreas que rolam. Em Lua não há como desenhar dentro de uma GUI, e um gráfico, uma forma de onda ou uma roda de cores perde o recorte, a ordem, o foco e a acessibilidade. O trabalho dá a um tipo de componente em Lua um `render(bounds, list)` que grava desenhos numa lista em lote, sem chamada por desenho cruzando a fronteira, e dá ao app uma descrição por quadro dos elementos de acessibilidade do que ele desenha, uma lista de `{id, bounds, role, label, actions}` que o C++ compara com a anterior, para jogos num `playArea` e GUIs desenhadas pelo app.

#### Acceptance criteria

- [ ] O que a descrição pede existe em C++ e em Lua, com testes de núcleo e de Lua que provam o comportamento, e sem chamada por item atravessando a fronteira do Lua nos caminhos quentes.
- [ ] A referência e o guia do módulo mostram o recurso com exemplos completos, e um teste do projeto de testes o demonstra onde fizer sentido.

#### Attachments

- None

### KB-466

- **Title:** Efeitos de rich text em lote, sem alocação por glifo
- **Status:** todo
- **Type:** improvement
- **Priority:** medium
- **Complexity:** 4

#### Description

A auditoria de 2026-12-07 do que o C++ faz e o Lua não alcança achou esta lacuna, depois que o dono pediu que todo poder da engine chegue ao Lua e às linguagens de binding que vierem.

O `graphics2d.registerTextEffect` chama o Lua para cada glifo em cada quadro e cria duas tabelas e uma string por glifo (`RichTextBinding::pushEffectGlyph` e `pushEffectAttributes`), o que quebra a regra de que um quadro igual ao anterior não aloca nada no texto. O trabalho troca isso por uma chamada por trecho de texto e por quadro sobre buffers planos (deslocamento, cor e visibilidade de cada glifo), e por efeitos descritos por dados (quadros-chave sobre o índice do glifo e o tempo) que o C++ avalia sem Lua. Testes com o `test::AllocationTracker` e uma medição no `haylen engine bench`.

#### Acceptance criteria

- [ ] O que a descrição pede existe em C++ e em Lua, com testes de núcleo e de Lua que provam o comportamento, e sem chamada por item atravessando a fronteira do Lua nos caminhos quentes.
- [ ] A referência e o guia do módulo mostram o recurso com exemplos completos, e um teste do projeto de testes o demonstra onde fizer sentido.

#### Attachments

- None

### KB-467

- **Title:** Recursos a partir de bytes e pixels em lote
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5

#### Description

A auditoria de 2026-12-07 do que o C++ faz e o Lua não alcança achou esta lacuna, depois que o dono pediu que todo poder da engine chegue ao Lua e às linguagens de binding que vierem.

O C++ cria vários recursos a partir de bytes na memória, e o Lua só os carrega por um caminho do pacote. Por isso um app em Lua não usa o que baixa ou o que a pessoa escolhe. Faltam:
- A fonte TrueType de bytes (`text::TrueTypeFont`).
- O vídeo de bytes ou do armazenamento (`graphics::Video::load(Opener)`). O `VideoPlugin` também precisa adotar um vídeo feito assim, o que falta no C++ também.
- O shader de bytes (`graphics::Shader::parse`).
- O mapa e o mundo do Tiled de JSON em memória (`tiled::Map::parse`, `tiled::World::parse`).
- O glTF de bytes com os seus limites (`gltf::Reader::read` e `gltf::Limits`).
- A LUT de cor de dados (`graphics::ColorLut`).
- A leitura e a escrita dos pixels de uma imagem em lote, e uma imagem feita de RGBA cru (`graphics::Image::getPixels` e `getWritablePixels`), no lugar de `pixel` e `setPixel` por pixel.

Cada um com versão assíncrona onde o trabalho é pesado, testes de Lua e referência.

#### Acceptance criteria

- [ ] O que a descrição pede existe em C++ e em Lua, com testes de núcleo e de Lua que provam o comportamento, e sem chamada por item atravessando a fronteira do Lua nos caminhos quentes.
- [ ] A referência e o guia do módulo mostram o recurso com exemplos completos, e um teste do projeto de testes o demonstra onde fizer sentido.

#### Attachments

- None

### KB-468

- **Title:** Ganchos de quadro e de registro que faltam ao Lua
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 4
- **Dependencies:** [KB-365](#kb-365), pelos estágios com nome.

#### Description

A auditoria de 2026-12-07 do que o C++ faz e o Lua não alcança achou esta lacuna, depois que o dono pediu que todo poder da engine chegue ao Lua e às linguagens de binding que vierem.

Faltam ao Lua estes ganchos que o C++ tem:
- `lateUpdate` e `renderOverlay` nos autoloads, para uma câmera que segue o que as árvores de nós moveram e para o que desenha acima das transições.
- `graphics2d.addCanvasOverlay(fn, {owner})`, que desenha sobre cada canvas, como o `Renderer2D::addCanvasOverlay` que só a depuração usa.
- Um ouvinte do log, entregue em lote uma vez por quadro, para uma tela de log dentro do app e para mandar erros adiante.
- `scene.addEffect(name, factory, {owner})`, que registra um efeito de transição com nome que recebe cor e direção.
- A oferta de um desenho qualquer à seleção do inspetor (`pick = valor` nas chamadas de desenho).

#### Acceptance criteria

- [ ] O que a descrição pede existe em C++ e em Lua, com testes de núcleo e de Lua que provam o comportamento, e sem chamada por item atravessando a fronteira do Lua nos caminhos quentes.
- [ ] A referência e o guia do módulo mostram o recurso com exemplos completos, e um teste do projeto de testes o demonstra onde fizer sentido.

#### Attachments

- None

### KB-469

- **Title:** Regras de contato por dados no 2D e no 3D
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 6
- **Dependencies:** [KB-374](#kb-374), pelo `ContactListener2D`.

#### Description

A auditoria de 2026-12-07 do que o C++ faz e o Lua não alcança achou esta lacuna, depois que o dono pediu que todo poder da engine chegue ao Lua e às linguagens de binding que vierem.

Em C++, um plugin rejeita ou muda um contato da física 3D com `physics3d::ContactListener3D`, e o 2D guarda o pre-solve da Box2D só para o `OneWayFilter`. Nenhum dos dois chega ao Lua, e o contato roda nas threads do passo, onde o Lua nunca roda. O trabalho dá ao 2D e ao 3D regras de contato descritas por tabelas, que um ouvinte embutido em C++ lê: plataformas de um lado por corpo ou forma, pares ignorados por categoria ou grupo, e atrito e restituição trocados por categoria. Com o mesmo formato nas duas dimensões, testes de Lua e um teste do projeto de testes com o problema e a solução lado a lado.

#### Acceptance criteria

- [ ] O que a descrição pede existe em C++ e em Lua, com testes de núcleo e de Lua que provam o comportamento, e sem chamada por item atravessando a fronteira do Lua nos caminhos quentes.
- [ ] A referência e o guia do módulo mostram o recurso com exemplos completos, e um teste do projeto de testes o demonstra onde fizer sentido.

#### Attachments

- None

### KB-470

- **Title:** Entrada sintética e gamepads virtuais
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5

#### Description

A auditoria de 2026-12-07 do que o C++ faz e o Lua não alcança achou esta lacuna, depois que o dono pediu que todo poder da engine chegue ao Lua e às linguagens de binding que vierem.

O C++ injeta eventos da plataforma com `core::Engine::handleEvent`, e o Lua só alimenta o mapa de ações com `input.setVirtualButton` e `setVirtualStick`. Por isso um teste, um tutorial que joga sozinho ou um controle remoto pela rede não apertam teclas, não tocam na tela e não digitam texto que a UI e os gestos vejam. Também nenhum plugin, em C++ ou em Lua, acrescenta uma fonte de gamepads, porque eles vêm só do `port::Host::pollGamepads`. O trabalho acrescenta a injeção de teclado, mouse, toque e texto pelo Lua e um gamepad virtual que um plugin ou o Lua escreve uma vez por quadro e que o app vê como qualquer gamepad.

#### Acceptance criteria

- [ ] O que a descrição pede existe em C++ e em Lua, com testes de núcleo e de Lua que provam o comportamento, e sem chamada por item atravessando a fronteira do Lua nos caminhos quentes.
- [ ] A referência e o guia do módulo mostram o recurso com exemplos completos, e um teste do projeto de testes o demonstra onde fizer sentido.

#### Attachments

- None

### KB-471

- **Title:** Efeitos de áudio novos e cadeias descritas por dados
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 5

#### Description

A auditoria de 2026-12-07 do que o C++ faz e o Lua não alcança achou esta lacuna, depois que o dono pediu que todo poder da engine chegue ao Lua e às linguagens de binding que vierem.

Em C++, um plugin escreve um `audio::Effect` próprio, que roda na thread de tempo real, onde o Lua nunca roda. O Lua escolhe só os filtros, o delay, a reverb e o limitador. O trabalho acrescenta compressor, distorção, chorus e flanger, ganho e pan, mudança de altura e bitcrusher como efeitos embutidos, e uma cadeia de efeitos descrita por uma tabela, com parâmetros que as tweens animam, para que o Lua monte o som que um app precisa sem DSP próprio.

#### Acceptance criteria

- [ ] O que a descrição pede existe em C++ e em Lua, com testes de núcleo e de Lua que provam o comportamento, e sem chamada por item atravessando a fronteira do Lua nos caminhos quentes.
- [ ] A referência e o guia do módulo mostram o recurso com exemplos completos, e um teste do projeto de testes o demonstra onde fizer sentido.

#### Attachments

- None

### KB-472

- **Title:** Pose 3D e malhas em lote, fora da thread do quadro
- **Status:** todo
- **Type:** improvement
- **Priority:** medium
- **Complexity:** 4
- **Dependencies:** [KB-038](#kb-038).

#### Description

A auditoria de 2026-12-07 do que o C++ faz e o Lua não alcança achou esta lacuna, depois que o dono pediu que todo poder da engine chegue ao Lua e às linguagens de binding que vierem.

Uma IK ou uma pose procedural em Lua custa uma chamada por osso por quadro (`pose:setTransform`), e o `graphics3d.newMesh` gera normais e tangentes e valida a malha na thread do quadro. O trabalho acrescenta:
- `pose:readTransforms(buffer)` e `pose:writeTransforms(buffer)` com um `FloatBuffer`, como `world:readTransforms`.
- `graphics3d.newMeshAsync`, que prepara os dados no pool de tarefas e só envia à GPU na thread do quadro.
- O `MeshData3D` em Lua, com as etapas de normais, tangentes e triângulos degenerados.

#### Acceptance criteria

- [ ] O que a descrição pede existe em C++ e em Lua, com testes de núcleo e de Lua que provam o comportamento, e sem chamada por item atravessando a fronteira do Lua nos caminhos quentes.
- [ ] A referência e o guia do módulo mostram o recurso com exemplos completos, e um teste do projeto de testes o demonstra onde fizer sentido.

#### Attachments

- None

### KB-473

- **Title:** Funções pequenas que faltam ao Lua
- **Status:** todo
- **Type:** feature
- **Priority:** low
- **Complexity:** 3

#### Description

A auditoria de 2026-12-07 do que o C++ faz e o Lua não alcança achou esta lacuna, depois que o dono pediu que todo poder da engine chegue ao Lua e às linguagens de binding que vierem.

São funções públicas do C++ sem forma em Lua, cada uma conferida no binding e na referência:
- `storage`: `clearMigrations`.
- `assets`: `groupPaths`.
- `graphics2d`: o tipo e as opções do canvas atual, e `CameraRig` com `setOptions`, `options` e `zones`.
- `animation2d`: `Skeleton::seekTrack` e `getTrackWeight`, e `AnimatedBatch::addAnimation`.
- `physics2d`: `isDroppingThrough`, e `addStepHook`, como no 3D.
- `tiled`: a colisão avulsa de grade `TileCollision`.
- `nodes2d`: o sinal `destroyed` da árvore.
- `ui`: `gui:measure`, `ui.presentations()` e `ui.messages()`.
- `graphics`: a segmentação de texto (`Segmenter`).
- `graphics3d`: o formato e a convenção de profundidade, as amostras padrão, `isCapturing` e `isSettling`, e o EV100 da câmera física.
- `physics3d`: o gancho de fim do mundo, `querySoftBodies`, `lastStep`, a escolha do backend em `newWorld` e `ForceField3D:contains`.
- `navigation3d`: `Crowd:setFilter` e as leituras de `SourceGeometry`.
- `animation3d`: as edições de uma trilha só.
- `haylen`: a lista dos plugins da engine.
- `haylen.imgui`: os menus e os controles que faltam.

Testes de Lua e referência de cada um.

#### Acceptance criteria

- [ ] O que a descrição pede existe em C++ e em Lua, com testes de núcleo e de Lua que provam o comportamento, e sem chamada por item atravessando a fronteira do Lua nos caminhos quentes.
- [ ] A referência e o guia do módulo mostram o recurso com exemplos completos, e um teste do projeto de testes o demonstra onde fizer sentido.

#### Attachments

- None

### KB-474

- **Title:** A base para uma segunda linguagem de binding
- **Status:** todo
- **Type:** refactor
- **Priority:** medium
- **Complexity:** 8
- **Dependencies:** [KB-363](#kb-363) (registro de tipos), [KB-370](#kb-370) (contrato de plugins em toda linguagem), [KB-379](#kb-379) (rede em C++) e [KB-402](#kb-402) (prova da exportação).

#### Description

A auditoria de 2026-12-07 do que o C++ faz e o Lua não alcança achou esta lacuna, depois que o dono pediu que todo poder da engine chegue ao Lua e às linguagens de binding que vierem.

O dono quer que todo poder da engine chegue ao Lua e a qualquer linguagem futura, como Swift, por um módulo de binding igual à camada Lua. O núcleo já é neutro em donos, nomes de enum, eventos registrados, ponte e data views. Ainda há quatro problemas:
- **Um lugar só para cada gancho de runtime de script.** São eles: `Engine::setEntryObserver`, `DevelopmentSession::setExtension`, `HotReloadPlugin::setScripts` e o `setScriptMemory`, o `setScriptSignals` e o `setScriptValues` do `DebugPlugin`. Por isso duas linguagens interpretadas no mesmo app se sobrescrevem.
- **O núcleo nomeia o Lua.** Ele aparece em `io::Package::isLuaBytecode`, em `content::Error::LuaBytecodeIncompatible`, no campo `luaAbi` do manifesto, no `.lua` do `PackageWatcher` e do manifesto e no `source/main.lua` do hot reload.
- **O registro de tipos só descreve eventos.** Os 84 tipos são todos eventos, então cada binding é escrito à mão: cerca de 80 mil linhas no Lua.
- **As conclusões assíncronas têm formas variadas.** Os erros muitas vezes vêm em texto, e cada binding adapta cada forma.

O trabalho troca os ganchos por um serviço `ScriptRuntime` por linguagem numa lista e torna os módulos compilados neutros, com a ABI e as extensões que o runtime registra. Ele também registra os tipos de objeto e as estruturas de opções com propriedades e métodos, para um binding gerado ou guiado pelo registro, e cria um tipo de conclusão do núcleo com valor ou erro tipado, dono e cancelamento. O trabalho também move para o núcleo a lógica reaproveitável que hoje vive nos bindings (busca de grade com buffers reaproveitados e cópia para o trabalho em segundo plano) e escreve um guia do que um módulo de binding de outra linguagem precisa dar. Arquivos, zip, criptografia, datas e XML, que hoje só os módulos Lua do Varn dão, ganham uma API pública em C++ ao lado do HTTP do [KB-379](#kb-379).

#### Acceptance criteria

- [ ] O que a descrição pede existe em C++ e em Lua, com testes de núcleo e de Lua que provam o comportamento, e sem chamada por item atravessando a fronteira do Lua nos caminhos quentes.
- [ ] A referência e o guia do módulo mostram o recurso com exemplos completos, e um teste do projeto de testes o demonstra onde fizer sentido.

#### Attachments

- None

### KB-475

- **Title:** Plugin da Steam no repositório de plugins
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Dependencies:** [KB-365](#kb-365)

#### Description

Em 2026-12-07 o dono pediu tarefas para tudo o que a conversa sobre plugins levantou. O plugin da Steam, no repositório irmão de plugins, embrulha o Steamworks no Windows, no Linux e no macOS: a biblioteca `steam_api` ao lado do executável, `SteamAPI_Init` e `RestartAppIfNecessary` no escopo de processo, `SteamAPI_RunCallbacks` num estágio do quadro, o overlay com o pedido de quadros enquanto ele está aberto num app que redesenha só quando algo muda, o Steam Input como dispositivo de entrada do mapa de ações, o teclado na tela do Steam Deck como sessão de texto, conquistas, estatísticas, placares, nuvem, Workshop como fonte de conteúdo e a rede P2P com pacotes em lote, tudo com API em Lua. Depende do contrato de plugins do [KB-365](#kb-365), do escopo de processo e das contribuições de arquivos no produto desktop.

#### Acceptance criteria

- [ ] O plugin roda num app de teste no Windows, no Linux e no macOS com a Steam aberta, com testes do que dá para automatizar sem conta real.
- [ ] O README do plugin documenta a API em Lua e a configuração de cada plataforma, e o `app package --format steam` empacota o app com o plugin.

#### Attachments

- None

### KB-476

- **Title:** Plugin dos serviços online da Epic no repositório de plugins
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7
- **Dependencies:** [KB-365](#kb-365)

#### Description

Em 2026-12-07 o dono pediu tarefas para tudo o que a conversa sobre plugins levantou, a partir do exemplo do SDK de serviços online da Epic. O plugin, no repositório irmão de plugins, embrulha a API em C do SDK com as bibliotecas prontas de cada plataforma (Windows, Linux, macOS, iOS e Android): a inicialização uma vez por processo no escopo de processo, o tick num estágio do quadro, os callbacks entregues ao Lua na thread do quadro, login, P2P com pacotes em lote, lobbies, sessões, conquistas e placares, com API em Lua. Depende do contrato de plugins do [KB-365](#kb-365), do escopo de processo e das contribuições de bibliotecas prontas no produto.

#### Acceptance criteria

- [ ] O plugin roda num app de teste em cada plataforma suportada, com testes do que dá para automatizar sem conta real.
- [ ] O README do plugin documenta a API em Lua e a configuração de cada plataforma.

#### Attachments

- None

### KB-477

- **Title:** Bloco 1 da GUI: base no renderizador 2D e a fonte padrão fora do Dear ImGui
- **Status:** todo
- **Type:** feature
- **Priority:** critical
- **Complexity:** 6
- **Parent:** [KB-431](#kb-431)

#### Description

Primeiro bloco do plano da GUI própria, que pertence ao [KB-431](#kb-431) e começa a implementação dele. O bloco já está em andamento e mantém o número e o conteúdo que tem no quadro. Ele dá ao renderizador 2D o que a GUI nova precisa para desenhar sem o Dear ImGui e tira a fonte padrão do pacote do Dear ImGui. Não espera nenhum bloco do contrato de plugins, porque não muda nada que um plugin alcança.

Itens:

1. Uma pilha de transformações em `graphics2d::Renderer2D`, com `pushTransform(const math::Transform2D&)` e `popTransform`, aplicada a todo desenho do canvas atual (sprites, formas, texto, malhas, traços, nine-slices e vidro) em `engine/src/2d/graphics/Renderer2D.cpp` e nos batchers, sem alocar depois de aquecida.
2. Uma pilha de tintas, `pushTint(math::Color)` e `popTint`, que multiplica a cor de todo desenho.
3. O desenho público de um texto já diagramado, `Renderer2D::drawText(const text::Layout&, math::Vec2, const text::Style&, const DrawOrder&)`, a partir do `drawTextLayout` privado, ou o glyph run do [KB-381](#kb-381) se aquele cartão entrar antes.
4. Recortes arredondados por uma máscara com a forma de um retângulo arredondado, `pushClip(const math::Rect&, float radius)`, desenhada com o programa de formas.
5. O Lua ganha nos canvases de `haylen.graphics2d` o `canvas:pushTransform`, o `pushTint`, o `drawText` com um layout de `haylen.text` e o `pushClip` arredondado.
6. O mesmo arquivo Roboto Medium, com a sua licença, vai para `engine/fonts/`, e o `engine/CMakeLists.txt` passa a embuti-lo de lá em vez de `${imgui_SOURCE_DIR}/misc/fonts/Roboto-Medium.ttf`, com os mesmos bytes, para nenhum texto mudar.

Testes: em `engine/tests/2d/graphics/`, sobre os quadros que o `gpu::NullDevice` grava, uma forma girada e escalada cai onde a transformação manda, pushes aninhados se compõem e a tinta multiplica a cor de cada tipo de desenho. Um layout desenhado duas vezes não aloca. Um teste de imagem confere o recorte arredondado contra uma referência. Os testes de Lua ficam em `engine/lua/tests/2d/graphics/`. Uma verificação confere que os bytes da fonte são os mesmos de antes.

Docs: `docs/2d/graphics.md` e `docs/lua-api/graphics2d.md` descrevem as pilhas, o desenho de texto e os recortes arredondados.

Portões: os de todo bloco do plano, que são `haylen engine format --check`, `uv run pytest`, `haylen test` com `HAYLEN_WARNINGS_AS_ERRORS` e, na máquina Linux do lote, `haylen test --compiler gcc`, o projeto de testes inteiro em `haylen-headless samples/tests`, capturas antes e depois das categorias `interface`, `text` e `accessibility` no player de desktop com Metal e no navegador com WebGPU e WebGL2, os testes de UI de `samples/tests/ui-tests` no simulador do iOS e no emulador do Android e os testes de alocação do quadro repetido da UI. Como o bloco muda shaders, o tempo de GPU dos programas alterados é medido numa camada que cobre a tela no Adreno 610 dos celulares do lote e no iPhone do dono, contra os números de antes.

#### Acceptance criteria

- [ ] O `pushTransform`, o `pushTint`, o `drawText` e o `pushClip` arredondado existem em C++ e em Lua, com testes sobre os quadros gravados e um teste de imagem do recorte.
- [ ] Desenhar o mesmo layout duas vezes e repetir um quadro com transformações não alocam, conferido pelo `test::AllocationTracker`.
- [ ] A fonte padrão vem de `engine/fonts/` com a sua licença e os mesmos bytes, e as capturas de `interface` e `text` ficam iguais.
- [ ] O tempo de GPU dos programas alterados no Adreno 610 e no iPhone do dono não piorou.
- [ ] Os portões de todo bloco passaram, e os docs descrevem as capacidades novas.

#### Attachments

- None

### KB-478

- **Title:** Bloco 2 da GUI: identidade dos nós com estado guardado e invalidação
- **Status:** todo
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 7
- **Parent:** [KB-431](#kb-431)

#### Description

Pertence ao [KB-431](#kb-431). O bloco dá a cada nó da GUI uma identidade própria da engine, guarda o estado transitório pela chave do nó em vez do armazenamento do Dear ImGui e marca só o que cada mudança de propriedade invalida. Não espera nenhum bloco do contrato de plugins.

Itens:

1. O `ui::NodeHandle` (índice e geração) e uma tabela de nós em cada GUI que entrega handles e detecta handles velhos, em `engine/include/haylen/ui/NodeHandle.hpp` e `engine/src/ui/NodeTable.cpp`.
2. A `ui::NodeKey`, feita do id ou do tipo e da posição entre os irmãos sob a chave do pai, que substitui o `Component::key` e o `ImGuiID` que ele guarda, e o `ui::TargetId` (handle e parte).
3. O `ui::NodeStateStore` de cada GUI, que guarda o estado transitório pela chave através de `replaceChildren` e do hot reload: foco, toque pressionado, posição da rolagem, estado aberto e, nos blocos seguintes, a sessão de edição, os estilos resolvidos e a vista nativa do nó. O estado que o armazenamento do Dear ImGui guardava por id, a rolagem das janelas filhas e o estado aberto das árvores e dos acordeões, passa para ele.
4. O `ui::InteractionState` com todos os estados da seção 6.5 do desenho (hovered, pressed, focused, focus visible, focus within, selected, checked, indeterminate, expanded, disabled, read only, invalid, editing, empty, dragging, drop target e loading) em cada componente, preenchido por enquanto a partir do estado do item do Dear ImGui e lido pelo `Widgets` em vez de consultas ao Dear ImGui.
5. A `ui::Invalidation` (pintura, estilo, layout, estrutura e acessibilidade) com bits sujos em cada componente, e cada leitura de propriedade do `PropertyReader` declara o que invalida, tipo por tipo em `engine/src/ui/components/`.
6. O `Gui::set` marca só o que cada propriedade alterada invalida, e cada GUI mantém a lista dos nós sujos num armazenamento que guarda a sua capacidade.

Testes em `engine/tests/ui/`: slots reaproveitados e handles velhos, uma subárvore reconstruída que mantém o foco, a rolagem e o estado aberto, uma mudança de texto que marca pintura e layout e uma mudança de cor que marca só pintura.

Docs: a seção do modelo de nós em `docs/ui/ui.md`.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`, porque o bloco mexe em tempos de vida e memória.

#### Acceptance criteria

- [ ] Os nós têm handle, chave e alvo próprios, e nenhum componente guarda um `ImGuiID` como chave.
- [ ] Uma subárvore reconstruída por `replaceChildren` ou pelo hot reload mantém o foco, a rolagem e o estado aberto, com testes.
- [ ] Cada propriedade declara o que invalida, e os testes provam que uma cor marca só pintura e um texto marca pintura e layout.
- [ ] Os portões de todo bloco e os sanitizers de memória e de threads passaram, e o `docs/ui/ui.md` descreve o modelo de nós.

#### Attachments

- None

### KB-479

- **Title:** Bloco 3 da GUI: propriedades e eventos tipados dos componentes
- **Status:** todo
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 8
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-478](#kb-478), Bloco 4 do contrato de plugins, [KB-363](#kb-363)

#### Description

Pertence ao [KB-431](#kb-431) e leva para ele o [KB-395](#kb-395), que entrou no [KB-431](#kb-431) e cuja parte de superfícies vem no bloco 30. O bloco tira o JSON de dentro do C++ da UI: as propriedades de cada tipo de componente ficam no registro de tipos da engine e os eventos passam a ser tipos do C++. Espera o bloco 4 do contrato de plugins, porque as propriedades e os eventos dos tipos atravessam o contrato pelo registro de tipos.

Itens:

1. Cada tipo de componente ganha um `describe(core::TypeBuilder<Kind>&)` estático com as suas propriedades, as marcas `inspect` e `animate`, as faixas e as unidades, as suas partes e os seus estados próprios, e o plugin de UI registra os tipos no registro de tipos da engine quando inicia.
2. O `PropertyReader` lê JSON e tabelas de Lua pelas descrições, com as mesmas mensagens, então cada nome de propriedade é escrito uma vez só.
3. O `Gui::getProperties` e o `gui:get` leem os valores atuais pelo registro, e a segunda cópia das propriedades em JSON dentro de `ui::Gui` sai.
4. O `ui::Event` (nome e JSON) dá lugar a eventos tipados aninhados em cada tipo, como `Button::Clicked`, `Slider::Changed` e `TextField::Submitted`, registrados como eventos e enfileirados por GUI num armazenamento que guarda a sua capacidade. O C++ escuta pelo tipo.
5. Cada evento tipado chega ao Lua como uma tabela dos seus campos registrados, então cada handler e cada listener de Lua recebe o mesmo que recebe hoje. Os testes de Lua de `engine/lua/tests/ui/` continuam verdes sem mudança, o que prova isso.
6. Os tweens animam pelo nome as propriedades marcadas com `animate`, através do `core::PropertyTrack`.

Testes: um clique entregue ao C++ e ao Lua depois de aquecido não aloca, o registro lista todo tipo com as suas partes, e as mensagens de valores errados de propriedades continuam as mesmas.

Docs: `docs/ui/ui.md` para propriedades e eventos, e `docs/core/types.md` para os tipos da UI no registro.

Portões: os de todo bloco do plano.

#### Acceptance criteria

- [ ] Todo tipo de componente está no `core::TypeRegistry` com as suas propriedades, partes e estados, e o `PropertyReader` lê por essas descrições.
- [ ] O `ui::Event` com JSON e a segunda cópia das propriedades saíram, e os eventos são tipados no C++ e chegam ao Lua como antes, com os testes de Lua inalterados e verdes.
- [ ] Um tween anima uma propriedade de um componente pelo nome, com teste.
- [ ] Um clique entregue ao C++ e ao Lua não aloca depois de aquecido, conferido pelo `test::AllocationTracker`.
- [ ] Os portões de todo bloco passaram, e os docs descrevem o estado novo.

#### Attachments

- None

### KB-480

- **Title:** Bloco 4 da GUI: o motor de layout por restrições
- **Status:** todo
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 9
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-479](#kb-479), Bloco 4 do contrato de plugins

#### Description

Pertence ao [KB-431](#kb-431) e cobre a parte de layout do [KB-275](#kb-275), que fecha com o bloco 13. O bloco separa a medida e o arranjo do desenho: o layout passa a ser um motor próprio por restrições, com cache e fronteiras de relayout, e o desenho só usa o retângulo arranjado. Espera o bloco 4 do contrato de plugins, porque a interface de um tipo de componente é escrita uma vez como registro do contrato.

Itens:

1. `ui::Constraints` (mínimo e máximo por eixo com os modos exato, no máximo e sem limite), `ui::LayoutContext` e `ui::LayoutStats`, em `engine/src/ui/layout/`.
2. `Component::measure` e `Component::arrange` em volta de `measureContent(LayoutContext&, const Constraints&)` e `arrangeContent`, com margens, preenchimentos, tamanhos fixos, mínimos e máximos, porcentagens do pai e proporção como `clampWidth`, `boundWidth` e `fitAspect` fazem hoje, e os lados lógicos (`start`, `end`, `horizontal` e `vertical`) ao lado dos físicos.
3. O cache de layout dentro do nó (o último arranjo e um anel de quatro medidas) com as regras de compatibilidade do desenho, o arredondamento das bordas em pixels, a propagação do sujo até as fronteiras de relayout e a lista de raízes de relayout por GUI, diagramadas a cada quadro antes do desenho.
4. Os contêineres portados: `column`, `row` com quebra e `alignItems = 'baseline'`, `grid`, `stack`, `scroll`, `safeArea`, âncoras, `tabs`, `accordion`, `carousel`, `card`, `panel`, `formField`, `settingsForm` e `collection` pelo `SizeCache`, e `position = 'absolute'` com `inset`, `zIndex` e `overflow` em todo nó.
5. A medida de todo tipo folha portada, com os layouts de texto guardados no nó e a primeira linha de base de um texto informada.
6. O `Component::render` desenha no retângulo arranjado e para de medir, então o desenho não decide mais tamanhos. Os caches de medida do `Context` que o layout substitui saem.
7. Os contadores de layout aparecem na janela de estatísticas e em `debug.stats()`.

Testes: os `LayoutTests`, os `AnchorTests` e os testes de layout de cada tipo continuam verdes. Entram testes de acerto do cache, de fronteiras (uma mudança num item de lista diagrama só a sua linha), de lados lógicos da direita para a esquerda, de linhas de base de um rótulo e de um campo numa linha, de filhos absolutos com `zIndex` na ordem de pintura e de toque, de arredondamento sem frestas em escalas fracionárias e um teste de alocação do relayout de uma folha numa lista longa.

Demonstração: o teste `GUI-038` (Layout), ou o próximo código livre da categoria, em `samples/tests/source/categories/interface/`, listado em `samples/tests/README.md`, mostra uma linha alinhada pela linha de base, um selo posto em posição absoluta num cartão, irmãos reordenados por `zIndex`, um contêiner que um slider estreita até os filhos quebrarem de linha e os contadores de layout ao vivo, com o cartão do código da árvore.

Docs: a seção de layout de `docs/ui/ui.md`, `docs/lua-api/ui.md` para as propriedades novas e `docs/lua-api/debug.md` para os contadores.

Portões: os de todo bloco do plano.

#### Acceptance criteria

- [ ] Todo tipo de componente mede e arranja pelo protocolo de restrições, e o desenho não mede mais nada.
- [ ] O cache, as fronteiras de relayout, os lados lógicos, as linhas de base, os filhos absolutos e o arredondamento têm testes, e os testes de layout de antes continuam verdes.
- [ ] O relayout de uma folha numa lista longa não aloca, conferido pelo `test::AllocationTracker`.
- [ ] O teste `GUI-038` do projeto de testes mostra cada capacidade de forma interativa, com o cartão de código.
- [ ] Os portões de todo bloco passaram, e os docs e a referência descrevem as propriedades e os contadores novos.

#### Attachments

- None

### KB-481

- **Title:** Bloco 5 da GUI: o programa de caixas do renderizador 2D
- **Status:** todo
- **Type:** feature
- **Priority:** critical
- **Complexity:** 8
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-477](#kb-477), Bloco 4 do contrato de plugins

#### Description

Pertence ao [KB-431](#kb-431). O bloco dá ao renderizador 2D a caixa da seção 7 do desenho, que a GUI usa para pintar todo nó e toda parte: cantos de dois raios, bordas por lado, formas de canto, gradientes e sombras analíticas, cada recurso numa variante que só os seus desenhos pagam. Espera o bloco 4 do contrato de plugins, porque os pintores são escritos uma vez como registros do contrato.

Itens:

1. O programa de formas de `engine/shaders/` e o seu batcher em `engine/src/2d/graphics/` desenham a caixa: quatro cantos com dois raios cada, cobertura da função implícita sobre o comprimento do seu gradiente para cantos elípticos, larguras de borda por lado com o traço por dentro, centrado ou por fora, e o contorno pelos mesmos cantos.
2. As formas de canto `cut` e `superellipse` com o seu expoente, e o canto `continuous` com o expoente e a extensão medidos contra capturas dos controles do sistema do iOS no simulador, na variante `box_shape`.
3. Cores de borda por lado com as junções pela diagonal de cada canto (`box_sides`), e bordas tracejadas e pontilhadas pelo comprimento ao longo da borda, ajustadas a um número inteiro de traços por lado (`box_dashed`).
4. Gradientes lineares, radiais e cônicos lidos de uma textura de rampas que o renderizador empacota e guarda, uma linha por gradiente, reaproveitada entre quadros (`box_gradient`), para o fundo e para a borda.
5. Sombras analíticas como um quad por sombra (`shadow`), externas e internas, com espalhamento e os cantos da caixa, sem passe fora da tela.
6. O Lua ganha `canvas:drawBox(rect, box)` em `haylen.graphics2d`, com uma tabela de caixa de nomes iguais aos do modelo de estilo (`background`, `border`, `radius`, `cornerShape`, `shadows` e `outline`), e o C++ ganha `Renderer2D::drawBox(const math::Rect&, const graphics2d::Box&)`.

Testes em `engine/tests/2d/graphics/`: a variante que cada recurso escolhe nos quadros gravados, com uma caixa simples mantendo o programa de hoje, testes de imagem contra referências para cantos elípticos, cores por lado, tracejados, cada forma de canto, cada gradiente e as sombras internas e externas, rodados nos testes de GPU de cada dispositivo, e um teste de alocação de um quadro de cem caixas desenhado duas vezes.

Medida: o tempo de GPU de cada variante numa camada que cobre a tela, no Adreno 610 e no iPhone do dono, contra o retângulo arredondado simples, com os números escritos em `docs/2d/graphics.md`.

Demonstração: o teste `SPR-023` (Boxes), ou o próximo código livre da categoria de sprites, mostra uma caixa em que um painel de sliders e escolhas muda cada propriedade, ao lado de uma grade de caixas com cada recurso, com o cartão da chamada de `canvas:drawBox`.

Docs: `docs/2d/graphics.md` (caixas) e `docs/lua-api/graphics2d.md`.

Portões: os de todo bloco do plano, mais as capturas da categoria de sprites e o tempo de GPU dos programas alterados no Adreno 610 e no iPhone do dono.

#### Acceptance criteria

- [ ] O `drawBox` existe em C++ e em Lua com cantos elípticos, formas de canto, bordas por lado, tracejados, gradientes e sombras, cada recurso na sua variante.
- [ ] Os testes de imagem passam nos testes de GPU de cada dispositivo, e uma caixa simples mantém o programa de hoje.
- [ ] O quadro de cem caixas desenhado duas vezes não aloca, conferido pelo `test::AllocationTracker`.
- [ ] Os tempos de GPU de cada variante no Adreno 610 e no iPhone do dono estão medidos e escritos em `docs/2d/graphics.md`.
- [ ] O teste `SPR-023` mostra cada recurso de forma interativa, com o cartão de código, e os portões de todo bloco passaram.

#### Attachments

- None

### KB-482

- **Title:** Bloco 6 da GUI: listas de desenho com o pintor e o replay
- **Status:** todo
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 8
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-477](#kb-477), [KB-480](#kb-480), Bloco 4 do contrato de plugins

#### Description

Pertence ao [KB-431](#kb-431). O bloco faz cada nó gravar o que pinta numa lista de desenho própria, só quando a pintura está suja, e reproduz as listas pelo renderizador 2D com a transformação e a tinta de cada nó. Assim um quadro que repete o anterior não grava nada de novo, e a GUI deixa de remodelar os vértices do Dear ImGui. As capturas ficam iguais.

Itens:

1. A `ui::DrawList`, uma arena plana de comandos que guarda a sua capacidade, e o `ui::Painter` com `drawBox`, `drawShadows`, `drawShape`, `drawText`, `drawImage`, `drawNineSlice`, `drawOutline`, `pushClip`, `pushFade` e `drawChildren`, em `engine/src/ui/paint/`.
2. O `ui::Widgets` e o desenho de cada tipo passam para `paint(PaintContext&, Painter&)` com os valores de tema de hoje, gravando só quando a pintura está suja.
3. O `ui::DrawListPlayer`, que reproduz uma GUI com a transformação e a tinta de cada nó pelas pilhas do renderizador do bloco 1. O `Component::reshape` e o `reshapeSince` saem.
4. O cursor de texto, a seleção, o anel de foco e o destaque de hover ganham listas pequenas próprias, para piscar ou mudar sem regravar o nó.
5. O replay passa por callbacks de desenho da janela do Dear ImGui de cada GUI por enquanto, para a ordem com o que o Dear ImGui ainda desenha ficar certa.

Testes: os `SmoothEdgeTests`, `TransformTests`, `StyleTests` e `ThemeTests` continuam verdes. Entram testes de que o piscar do cursor e uma mudança de hover não gravam texto, e testes de alocação de um quadro repetido, de uma mudança de hover e de um tween de escala.

Capturas: todo teste da categoria `interface` em três escalas, nos temas claro, escuro e de alto contraste e com transparência reduzida, iguais antes e depois.

Docs: a seção de desenho de `docs/ui/ui.md`.

Portões: os de todo bloco do plano, e a matriz completa do CI no fim deste bloco, que fecha o primeiro grupo.

#### Acceptance criteria

- [ ] Todo tipo de componente pinta pelo `ui::Painter` numa `ui::DrawList`, e o `Component::reshape` e o `reshapeSince` saíram.
- [ ] O cursor, a seleção, o foco e o hover mudam sem regravar o texto do nó, com testes.
- [ ] O quadro repetido, uma mudança de hover e um tween de escala não alocam, conferido pelo `test::AllocationTracker`.
- [ ] As capturas de `interface` em três escalas e em cada tema ficam iguais antes e depois.
- [ ] Os portões de todo bloco e a matriz completa do CI passaram, e o `docs/ui/ui.md` descreve o desenho.

#### Attachments

- None

### KB-483

- **Title:** Bloco 7 da GUI: o modelo de estilo com partes e blocos de estado e de condição
- **Status:** todo
- **Type:** feature
- **Priority:** critical
- **Complexity:** 9
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-479](#kb-479), [KB-481](#kb-481), [KB-482](#kb-482)

#### Description

Pertence ao [KB-431](#kb-431) e entrega a meta que o dono subiu em 2026-12-07: a GUI controla e estiliza cada detalhe de cada componente, cada borda, cor, raio, tamanho, margem, preenchimento, sombra e elevação. O estilo vem do tipo, da sua variante, de classes, do próprio nó e dos seus estados e condições, sem seletores sobre a árvore, como o dono confirmou. Os temas que já existem ganham estilos de componente que reproduzem o visual de hoje, então as capturas ficam iguais.

Itens:

1. `ui::BoxStyle`, `ui::TextStyle`, `ui::Effects`, `ui::Paint`, `ui::Edges`, `ui::Corners`, `ui::BorderSide` e `ui::Shadow` em `engine/include/haylen/ui/style/`, cada um descrito pelo `core::TypeBuilder` com as marcas `inspect` e `animate`, e o leitor de valores de estilo (comprimentos, porcentagens, cores em toda forma da seção 6.3 do desenho, papéis do tema e pinturas) com as mensagens do `PropertyReader`.
2. Partes: cada tipo lista as suas partes na sua descrição, pela tabela da seção 6.4 do desenho, e um estilo guarda um bloco por parte.
3. Blocos de estado e de condição com chaves unidas por ponto, na ordem fixa do desenho, e as condições da GUI e do sistema (`compact`, `regular`, `portrait`, `landscape`, `dark`, `light`, `highContrast`, `forcedColors`, `reducedMotion`, `reducedTransparency`, `rtl`, `coarsePointer`, `finePointer`, `hoverCapable`, `screenReader` e os nomes das plataformas).
4. O `ui::ResolvedStyle` e a resolução pelas camadas da seção 6.6 do desenho (os padrões do tipo, o estilo e a variante do componente, as classes e o `style` do nó), com as propriedades de texto herdadas, um cache por conjunto de estados num armazenamento da GUI que guarda a sua capacidade e a invalidação de cada propriedade resolvida.
5. Os estilos de componente de cada tipo nos temas embutidos, lidos das métricas e superfícies de hoje para as capturas de `interface` ficarem iguais, e cada tipo pinta o nó e as partes com `drawBox` a partir do estilo resolvido.
6. O `style`, o `class` e o `variant` em todo nó no Lua, `gui:setStyle(id, style)` e `Gui::setStyle` no C++. O `Style` de hoje fica como o leitor dos papéis do tema que um estilo nomeia.

Testes em `engine/tests/ui/style/` e `engine/lua/tests/ui/`: a precedência das camadas com um nó em hover cujo fundo próprio vence a cor de hover do tema, chaves com ponto que pedem os dois estados, condições que trocam com a classe de largura da GUI e com o modo escuro do sistema, a herança das propriedades de texto, um hover que troca para um estilo resolvido em cache sem alocar, uma mudança de cor que marca só pintura, uma largura de borda que marca layout, e cada mensagem de erro de um valor errado.

Demonstração: o teste `GUI-039` (Style playground), ou o próximo código livre da categoria, mostra um botão, um cartão, um toggle e um slider cujas propriedades e partes um painel muda ao vivo (cada lado, cada canto, a forma dos cantos, bordas com estilos, sombras, contorno e gradientes), com chaves que forçam hover, pressed, focus visible, selected e disabled, e um cartão que imprime a tabela de estilo que o painel monta.

Docs: um guia novo, `docs/ui/styles.md`, com cada propriedade, valor, parte, estado, condição e a precedência, listado em `docs/ui/README.md`, e a referência de estilo em `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano, com as capturas de `interface` iguais antes e depois.

#### Acceptance criteria

- [ ] Cada propriedade de estilo de cada parte de cada tipo se define pelo tema, pela variante, por classes e pelo nó, com estados e condições, em C++ e em Lua.
- [ ] A precedência, as chaves com ponto, as condições, a herança e as mensagens de erro têm testes.
- [ ] Um hover que troca de estilo resolvido não aloca, e as invalidações de pintura e de layout de cada propriedade têm testes.
- [ ] Os temas embutidos reproduzem o visual de hoje, com as capturas de `interface` iguais antes e depois.
- [ ] O teste `GUI-039` mostra cada propriedade de forma interativa com o cartão de código, o guia `docs/ui/styles.md` existe e os portões de todo bloco passaram.

#### Attachments

- None

### KB-484

- **Title:** Bloco 8 da GUI: tokens e temas com as preferências de acessibilidade no estilo
- **Status:** todo
- **Type:** feature
- **Priority:** critical
- **Complexity:** 7
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-483](#kb-483)

#### Description

Pertence ao [KB-431](#kb-431). O bloco amplia o arquivo de tema com paleta, tokens, estilos de componente e classes, troca de tema animada e recarregada sem perder o estado, cores forçadas do sistema e a escala de texto de cada plataforma pela curva dela. Os temas que já existem mantêm as seções de hoje (`colors`, `metrics`, `fonts`, `surfaces` e `sounds`) como tokens do sistema e continuam iguais.

Itens:

1. O arquivo de tema ganha `palette`, `tokens` (as escalas de espaço, raio, elevação com pares de sombra e tinta, durações de movimento, curvas, molas, a escala tipográfica e a densidade), `components` (tipo, variante, partes e estados) e `classes`, e todo valor de estilo lê referências a tokens, em `engine/src/ui/Theme.cpp` e no `ThemeLibrary`.
2. Uma troca de tema marca só os nós cujo tipo lê um token que mudou, pelos tokens que cada tipo lista na sua descrição.
3. O `ui.setTheme(theme, {transition = ...})` interpola cada valor resolvido de cada GUI até o tema novo, e o hot reload de um tema ou de uma classe mantém o foco, a rolagem e a seleção.
4. A variante `forcedColors`, lida dos temas de contraste do Windows e do `forced-colors` dos navegadores pelo `platform::Theme`, mapeia os papéis de cor para as cores do sistema.
5. A escala tipográfica segue a curva de cada plataforma: `UIFontMetrics` nas plataformas da Apple, `TypedValue.applyDimension` com `COMPLEX_UNIT_SP` no Android (não linear a partir do Android 14), o zoom e o tamanho de fonte do navegador na web e o fator de escala de texto do Windows e do Linux, com `maxTextScale` nos nós.
6. O JSON Schema do arquivo de tema em `tools/haylen/schemas/theme.schema.json`, com um teste de pytest que confere todo tema do repositório contra ele.

Testes: referências a tokens resolvidas e seguidas numa troca de tema, uma troca que repinta só os tipos que leem um token alterado, uma troca animada que termina nos valores exatos do tema novo, um reload que mantém o foco e a rolagem, e a escala tipográfica nos maiores tamanhos de texto do iOS e do Android 14, no simulador e no emulador, comparada com os tamanhos do próprio sistema.

Demonstração: o teste `GUI-040` (Tokens and themes), ou o próximo código livre da categoria, mostra uma tela de formulários, listas e cartões sob paletas, densidades e escalas de elevação que um painel troca, com escuro, alto contraste e cores forçadas, a troca de tema animada e um cartão com a parte do arquivo de tema que o painel mudou.

Docs: `docs/ui/styles.md` (tokens e temas), a seção de temas de `docs/ui/ui.md` e `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano.

#### Acceptance criteria

- [ ] O arquivo de tema tem paleta, tokens, componentes e classes com o seu JSON Schema, e todo tema do repositório passa pelo schema.
- [ ] Uma troca de tema repinta só o que lê um token alterado, anima até os valores exatos do tema novo e, no hot reload, mantém o foco, a rolagem e a seleção, com testes.
- [ ] As cores forçadas do Windows e dos navegadores e a escala de texto de cada plataforma chegam ao estilo, com os tamanhos conferidos contra o sistema no simulador do iOS e no emulador do Android.
- [ ] O teste `GUI-040` mostra cada capacidade de forma interativa com o cartão de código, e os temas que já existiam continuam iguais nas capturas.
- [ ] Os portões de todo bloco passaram, e os docs descrevem tokens e temas.

#### Attachments

- None

### KB-485

- **Title:** Bloco 9 da GUI: transições com molas e a animação do layout
- **Status:** todo
- **Type:** feature
- **Priority:** critical
- **Complexity:** 8
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-482](#kb-482), [KB-483](#kb-483)

#### Description

Pertence ao [KB-431](#kb-431). O bloco faz todo valor de estilo mudar com transição, por curva ou por mola que guarda a velocidade, faz nós entrarem e saírem com movimento, anima o layout sem diagramar de novo e leva um elemento compartilhado de uma tela para a outra na navegação. O movimento reduzido do sistema vale para tudo.

Itens:

1. O `ui::MotionSet`, um pool por GUI que guarda a sua capacidade, com a interpolação de cada valor tipado de estilo pelas regras da seção 8 do desenho (cores em Oklab com alfa pré-multiplicado, gradientes parada por parada, listas de sombras e de filtros completadas, comprimentos por lado e por canto, expoentes de canto, transformações decompostas e valores discretos na metade), em `engine/src/ui/motion/`.
2. O `transition` e o `transitions` nos estilos, com durações, atrasos, curvas (tokens e Béziers cúbicas) e molas que guardam a velocidade quando o alvo muda, sempre partindo do valor que está na tela.
3. O `appear` e o `disappear`, com um nó que sai ficando inerte e sem foco até o seu movimento terminar.
4. O `animateLayout` nos contêineres, que desenha os filhos nos lugares antigos e anima a diferença pelas transformações do replay, então o layout roda uma vez só.
5. O `transitionId`, que o `ui::NavigationStack` usa para levar um nó da tela que sai até o nó da tela que chega.
6. O movimento reduzido termina de uma vez as transições `decorative` e encurta as `essential` para um cross-fade, e um movimento em andamento pede quadros até assentar quando o `window.redraw` é `onChange`.

Testes: cada regra de interpolação com valores conhecidos, um toque solto na metade que volta do valor que está na tela, uma mola com o alvo trocado duas vezes que mantém a velocidade, um nó que some e sai da GUI só quando o movimento termina, um item removido com `animateLayout` cujos irmãos deslizam sem um segundo layout, o movimento reduzido, e testes de alocação de um hover com transição e de uma mola com o alvo trocado.

Demonstração: o teste `GUI-041` (Transitions and springs) mostra botões, toggles e cartões com cada curva e cada mola lado a lado, com sliders de rigidez e amortecimento, e o teste `GUI-042` (Layout motion) mostra uma lista cujos itens entram, saem e trocam de ordem com `animateLayout` e uma grade de fotos que abre uma tela de detalhe por um elemento compartilhado, cada um com o seu cartão de código e com os próximos códigos livres da categoria.

Docs: uma seção de movimento em `docs/ui/styles.md`, `docs/ui/navigation.md` para os elementos compartilhados e `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`.

#### Acceptance criteria

- [ ] Todo valor de estilo anima com curva ou mola a partir do valor na tela, e cada regra de interpolação tem teste.
- [ ] O `appear`, o `disappear`, o `animateLayout` e o `transitionId` funcionam em C++ e em Lua, com testes, e o layout não roda duas vezes numa animação de layout.
- [ ] O movimento reduzido encurta ou termina cada transição pela sua categoria, e um app em `onChange` recebe quadros até o movimento assentar, com testes.
- [ ] Um hover com transição e uma mola com o alvo trocado não alocam, conferido pelo `test::AllocationTracker`.
- [ ] Os testes `GUI-041` e `GUI-042` mostram cada capacidade de forma interativa com os cartões de código, e os portões de todo bloco e os sanitizers passaram.

#### Attachments

- None

### KB-486

- **Title:** Bloco 10 da GUI: efeitos de grupo com filtros e máscaras
- **Status:** todo
- **Type:** feature
- **Priority:** critical
- **Complexity:** 8
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-481](#kb-481), [KB-483](#kb-483)

#### Description

Pertence ao [KB-431](#kb-431). O bloco dá aos nós opacidade de grupo, filtros, backdrops, máscaras, modos de mistura e recortes por forma, e leva os mesmos efeitos aos grupos de `haylen.graphics2d`, com o custo de cada efeito limitado pela área e medido numa GPU modesta.

Itens:

1. O `opacity` de um nó com filhos que se sobrepõem, o `filter` e o `mask` desenham a subárvore como um grupo do renderizador, e uma opacidade ou tinta simples multiplica as cores sem grupo, decidido por nó pelos limites dos filhos.
2. Filtros no fim de um grupo em `Renderer2D`: as funções de cor juntadas numa matriz de cor só enquanto o grupo compõe, e o `blur` e o `dropShadow` pelas imagens de meio tamanho que o vidro usa, com o custo limitado pela área.
3. O `backdrop` como vidro (o de hoje) ou como uma lista de funções de filtro aplicadas ao que fica atrás da forma, pelo caminho de backdrop dos desenhos de vidro.
4. Máscaras de gradientes e de imagens nos grupos, e o `blendMode` e o `clip` (`bounds`, `shape` ou um caminho) nos nós.
5. Filtros e máscaras nos grupos de `haylen.graphics2d`, `canvas:beginGroup{filter = ..., mask = ...}`, como toda capacidade 2D.

Testes: testes de imagem de cada função de filtro, do desfoque e da sombra projetada, de máscaras e de recortes com formas arredondadas nos testes de GPU de cada dispositivo, a escolha entre um grupo e uma tinta simples, e testes de alocação de um quadro repetido com um grupo desfocado.

Medida: o tempo de GPU de cada filtro e de um grupo desfocado no Adreno 610, escrito em `docs/2d/graphics.md`.

Demonstração: o teste `GUI-043` (Effects), ou o próximo código livre da categoria, mostra um cartão de foto com cada função de filtro em sliders, um backdrop desfocado e um fosco sobre um fundo que se move, uma máscara de gradiente que esmaece uma lista e os modos de mistura, com o cartão de código.

Docs: a seção de efeitos de `docs/ui/styles.md`, `docs/2d/graphics.md` e `docs/lua-api/graphics2d.md`.

Portões: os de todo bloco do plano, mais as capturas das categorias de sprites e de gráficos 2D e o tempo de GPU dos programas alterados no Adreno 610 e no iPhone do dono.

#### Acceptance criteria

- [ ] Opacidade de grupo, filtros, backdrops, máscaras, modos de mistura e recortes funcionam nos nós da GUI e nos grupos de `haylen.graphics2d`, com testes de imagem em cada dispositivo de GPU.
- [ ] Uma opacidade simples não abre grupo, com teste da escolha.
- [ ] Um quadro repetido com um grupo desfocado não aloca, conferido pelo `test::AllocationTracker`.
- [ ] Os tempos de GPU de cada filtro estão medidos no Adreno 610 e escritos nos docs.
- [ ] O teste `GUI-043` mostra cada efeito de forma interativa com o cartão de código, e os portões de todo bloco passaram.

#### Attachments

- None

### KB-487

- **Title:** Bloco 11 da GUI: camadas e o roteador de input
- **Status:** todo
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 7
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-478](#kb-478), [KB-482](#kb-482), Bloco 3 do contrato de plugins, Bloco 4 do contrato de plugins

#### Description

Pertence ao [KB-431](#kb-431) e é o estágio de UI que o [KB-383](#kb-383) espera. O bloco cria a pilha de camadas da UI, o ponto de extensão que plugins usam para pôr camadas próprias acima ou abaixo das GUIs, e o roteador de input que entrega os eventos da plataforma camada por camada. Tudo o que ainda roda no Dear ImGui passa a morar numa camada interna, a `ui::ImGuiLayer`, atrás da mesma interface que os plugins usam, e cada bloco seguinte tira algo dela. Espera os blocos 3 e 4 do contrato de plugins, porque camadas e filtros de input são registros do contrato e o input roda no estágio `input`.

Itens:

1. A `ui::Layer` (ordem, teste de toque, ponteiro, teclas, texto, desenho, `isAnimating` e provedor de acessibilidade) e a `ui::LayerStack`, com `UiPlugin::addLayer(layer, lifetime)`, em cabeçalhos públicos.
2. O `ui::InputRouter` com `PointerEvent` (com a pressão, a inclinação, a rotação e o hover da caneta), `KeyEvent`, `TextEvent` e `ActionEvent`, que recebe os eventos da plataforma em `UiPlugin::event`, enfileira e trata no começo do quadro, camada por camada a partir do topo.
3. O `ui::Backend` e tudo o que o Dear ImGui ainda desenha e alimenta entram na `ui::ImGuiLayer` interna, então o roteador alimenta o Dear ImGui só por essa camada.
4. O `ui.usingPointer()`, o `ui.usingKeyboard()`, o `UiPlugin::isUsingPointer` e o `isUsingKeyboard` respondem pelo roteador.
5. O roteador é o estágio de UI do [KB-383](#kb-383): `handle(const platform::Event&)` responde se a UI tomou o evento.
6. A camada de depuração fica no topo, e as janelas de depuração vão para ela, ainda desenhadas pelo Dear ImGui dentro dela.

Testes em `engine/tests/ui/`: a ordem das camadas, uma camada de teste que toma o ponteiro sobre uma GUI, uma camada de teste abaixo das GUIs do app, e as respostas de `usingPointer` e `usingKeyboard`.

Docs: a seção de input de `docs/ui/ui.md` e a seção de extensão de `docs/core/architecture.md`.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`, e a matriz completa do CI no fim deste bloco, que fecha o segundo grupo.

#### Acceptance criteria

- [ ] Um plugin acrescenta uma camada acima ou abaixo das GUIs pela interface pública e recebe ponteiro, teclas e desenho, com testes.
- [ ] Todo evento da plataforma passa pelo `ui::InputRouter`, e o Dear ImGui só recebe input pela `ui::ImGuiLayer`.
- [ ] O `ui.usingPointer()` e o `ui.usingKeyboard()` respondem pelo roteador, com testes.
- [ ] Os portões de todo bloco, os sanitizers e a matriz completa do CI passaram, e os docs descrevem as camadas e o roteador.

#### Attachments

- None

### KB-488

- **Title:** Bloco 12 da GUI: o modelo de documento de texto e o `haylen.text`
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 8
- **Parent:** [KB-431](#kb-431)

#### Description

Pertence ao [KB-432](#kb-432), cujo editor de texto e editor de código nos blocos 31 a 34 ficam sobre este modelo, e os campos de texto do bloco 18 também. O bloco não depende de nada da GUI e corre em paralelo com os blocos 1 a 11. Ele já está em andamento e mantém o número e o conteúdo que tem no quadro. Não espera nenhum bloco do contrato de plugins.

Itens:

1. O `text::Document`, uma rope em árvore B com somas de bytes, pontos de código, unidades UTF-16 e linhas, instantâneos imutáveis e conversões entre unidades, em `engine/include/haylen/text/Document.hpp` e `engine/src/text/`.
2. O `text::ChangeSet` com `map`, `compose` e `invert`, e a `text::Transaction`.
3. A `text::Selection` com vários intervalos, um intervalo principal, colunas de destino, junção de intervalos e o modo retangular.
4. A `text::History` com agrupamento por tipo de edição e por pausa, grupos, um limite por grupos e a revisão salva.
5. O `text::RangeSet`, mapeado pelos change sets.
6. As `text::LineHeights`, uma árvore de somas com estimativas.
7. O `text::RuleHighlighter` com arquivos de regras (JSON, só dados), o estado do fim de cada linha e o orçamento de tempo, com regras para Lua, JSON e a linguagem de shader da Haylen em `engine/data/` ou no conteúdo do projeto de testes.
8. O `haylen.text` no Lua (`text.Document`, transações, eventos de mudança com owners, `text.Highlighter` e busca), em `engine/lua/src/text/`, com testes em `engine/lua/tests/text/`.

Testes: testes de unidade de cada classe, sequências aleatórias de edições conferidas contra uma string simples, uma entrada de fuzzer para os arquivos de regras e benchmarks em `engine/bench` de inserções, buscas de linha e realce de um arquivo grande.

Docs: `docs/graphics/text.md` (documentos) e `docs/lua-api/text.md`, listado nos dois índices.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`.

#### Acceptance criteria

- [ ] O documento, os change sets, a seleção, o histórico, os conjuntos de intervalos, as alturas de linha e o destacador existem em C++ e em Lua, com testes de unidade e de edições aleatórias contra uma string.
- [ ] O fuzzer lê arquivos de regras hostis sem falhar, e os benchmarks de inserção, busca de linha e realce estão em `engine/bench` com os números registrados.
- [ ] A página `docs/lua-api/text.md` existe e está nos dois índices, e o `docs/graphics/text.md` descreve os documentos.
- [ ] Os portões de todo bloco e os sanitizers passaram.

#### Attachments

- None

### KB-489

- **Title:** Bloco 13 da GUI: lista de exibição com hit test e a arena de gestos
- **Status:** todo
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 9
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-480](#kb-480), [KB-487](#kb-487), Bloco 3 do contrato de plugins, Bloco 4 do contrato de plugins

#### Description

Pertence ao [KB-431](#kb-431), fecha o [KB-449](#kb-449) e fecha as partes de layout e de rolagem aninhada do [KB-275](#kb-275). O bloco tira do Dear ImGui o teste de toque, os itens, o scroll e as janelas filhas: cada GUI ganha uma lista de exibição, o toque é decidido nela em ordem de pintura e uma arena de gestos junta as regras de hoje de rolagem, arraste e toque longo. As GUIs do app saem da `ui::ImGuiLayer` e passam a reproduzir direto nos canvases da tela.

Itens:

1. A `ui::DisplayList` por GUI, feita depois do layout e da pintura, com retângulos relativos às suas áreas de rolagem, refeita só quando o layout, a estrutura, a transformação ou a visibilidade mudam, e com as entradas das vistas nativas do bloco 25.
2. O teste de toque em ordem de pintura com a `ui::PointerCoverage`, com as regras de hoje (controles tomam, superfícies bloqueiam e o espaço vazio de um contêiner deixa passar), e a propriedade `pointer` do nó.
3. A captura de ponteiro implícita e explícita, o cancelamento ao sair e ao esconder, e a entrada e saída de hover pelo ancestral comum, só para mouse e caneta, com o cursor do caminho em hover e o estado `hovered` do estilo.
4. A `ui::GestureArena` com o `Component::getGestureInterest`, que recebe as regras do `ScrollArbiter`, do `ScrollFinger`, do `Context::keepDrag`, do `takeDrag`, do `takeEdgeScroll` e do toque longo, com a tolerância em pontos.
5. O tratamento de ponteiro de cada tipo passa para `handlePointer`, e saem o `Widgets::addItem`, o `ItemAdd`, o `ItemHoverable`, o `ButtonBehavior` e o `InvisibleButton`, com o estado `pressed` vindo da arena.
6. O `scroll`, as coleções e as áreas de texto viram áreas de rolagem simples da lista de exibição (recorte, deslocamento, fades e a faixa da barra), sem janelas filhas do Dear ImGui, com a roda e o trackpad por `takeWheel` como hoje, e as GUIs do app saem da `ui::ImGuiLayer` para camadas de GUI do runtime que reproduzem direto nos canvases da tela.
7. O `touchStick` e o `touchButton` viram membros da arena que reivindicam o dedo na hora, com vários dedos ao mesmo tempo, e o defeito do [KB-449](#kb-449) fica corrigido com um teste de regressão: um dedo que sai do círculo do stick continua sendo do stick até soltar, e nada mais o recebe.

Testes: os `ScrollArbiterTests`, `ScrollerTests`, `WheelTests` e `NodeEventTests` continuam verdes. Entram testes da arena para cada regra do desenho, um segundo dedo, um arraste que começa num botão e rola, um fling parado por um dedo, o dedo do stick que sai do círculo em C++ e em Lua enquanto um segundo dedo gira a câmera, e testes de alocação de uma rolagem e de um fling. Testes de UI de rolagem e de toques no simulador do iOS e no emulador do Android, e as execuções no navegador da categoria `interface` com emulação de toque. Os testes de toque das categorias `interface`, `graphics-3d` e `physics-3d` são conferidos no simulador do iOS, no emulador do Android e no navegador.

Demonstração: o teste `GUI-044` (Gestures), ou o próximo código livre da categoria, mostra uma lista vertical de carrosséis horizontais de botões, um toque longo que abre um menu, um slider e um stick dentro de uma área de rolagem, com as decisões da arena ao vivo (que membro ganhou e por quê), e o cartão de código.

Docs: a seção de input de `docs/ui/ui.md` com a arena, e o guia de `docs/ui/` e a referência de `haylen.ui` dizendo que o dedo pertence ao controle de toque até soltar.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`.

#### Acceptance criteria

- [ ] O teste de toque, a captura, o hover e os gestos passam pela lista de exibição e pela arena, e nenhum código da UI chama `ItemAdd`, `ItemHoverable`, `ButtonBehavior` ou `InvisibleButton`.
- [ ] As áreas de rolagem não usam janelas filhas do Dear ImGui, e as GUIs do app reproduzem direto nos canvases da tela.
- [ ] Um dedo que pressiona um controle de toque fica com ele até soltar em qualquer ponto da tela, e um segundo dedo fora do controle continua girando a câmera, com um teste de C++ e um de Lua que falham sem a correção.
- [ ] Uma rolagem e um fling não alocam, conferido pelo `test::AllocationTracker`, e os testes de UI de rolagem e de toque passam no simulador do iOS, no emulador do Android e no navegador.
- [ ] O teste `GUI-044` mostra a arena de forma interativa com o cartão de código, e os portões de todo bloco e os sanitizers passaram.

#### Attachments

- None

### KB-490

- **Title:** Bloco 14 da GUI: a rolagem com a sensação de cada plataforma e as canetas
- **Status:** todo
- **Type:** improvement
- **Priority:** critical
- **Complexity:** 7
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-489](#kb-489)

#### Description

Pertence ao [KB-431](#kb-431). O visual é da Haylen e o comportamento é o de cada plataforma, como o dono confirmou: a rolagem ganha os perfis de física do iOS, do Android e do desktop, medidos contra as listas do próprio sistema, e a caneta chega à GUI com pressão, inclinação, rotação e hover em toda plataforma.

Itens:

1. Os perfis de física da seção 10 do desenho no `ui::Scroller` (`bounce`, `stretch`, `clamp` e `platform`, que escolhe um pela plataforma e pelo aparelho), em `engine/src/ui/Scroller.cpp`, com `scrollPhysics` no `scroll`, na `collection`, no `textArea` e nos temas.
2. O perfil `bounce` com as taxas de desaceleração do `UIScrollView` para a desaceleração normal e a rápida e o seu elástico, usado também na rolagem por trackpad do macOS.
3. O perfil `stretch` com a curva de fling do `OverScroller` do Android e o esticamento nas bordas do Android 12 e posteriores, desenhado como uma escala do conteúdo ao longo do eixo no replay.
4. O `clamp` mantém o decaimento de hoje com os passos suaves da roda para o Windows, o Linux e a web, e uma tela de toque nesses sistemas quica.
5. A medida de cada perfil contra o sistema: um teste de UI faz um fling num `UIScrollView` nativo e numa lista da GUI com a mesma velocidade no simulador do iOS, e num `RecyclerView` e numa lista da GUI no emulador do Android, compara a distância e a duração dentro de uma tolerância escrita no teste e falha quando elas se afastam.
6. A pressão, a inclinação, a rotação e o hover da caneta vêm de cada camada de plataforma (o `UITouch` com o hover do Apple Pencil pelo `UIHoverGestureRecognizer`, os tipos de ferramenta e os eixos do `MotionEvent` no Android, os eventos de caneta do SDL no Windows e no Linux e o `PointerEvent` na web) para o `ui::PointerEvent` e para os eventos de nó no Lua.

Testes em `engine/tests/ui/`: a curva de cada perfil com velocidades conhecidas, a transformação de esticamento nas bordas e os campos da caneta chegando a um nó pelo host headless.

Demonstração: o teste `GUI-045` (Scroll feel) mostra três listas lado a lado com `bounce`, `stretch` e `clamp` e uma quarta com `platform`, e o teste `INP-016` (Pens and hover) mostra um canvas que desenha com a pressão e a inclinação e mostra o ponto de hover de uma caneta acima da tela, cada um com o seu cartão de código e com os próximos códigos livres das suas categorias.

Docs: a seção de rolagem de `docs/ui/ui.md`, as canetas em `docs/input/` e `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano, com as capturas da categoria de input.

#### Acceptance criteria

- [ ] Os perfis `bounce`, `stretch`, `clamp` e `platform` existem com `scrollPhysics`, e a curva de cada um tem testes.
- [ ] Os testes de UI comparam o fling da GUI com o `UIScrollView` no simulador do iOS e com o `RecyclerView` no emulador do Android dentro da tolerância escrita.
- [ ] A pressão, a inclinação, a rotação e o hover da caneta chegam aos nós em C++ e em Lua em toda plataforma que os informa, com testes.
- [ ] Os testes `GUI-045` e `INP-016` mostram cada capacidade de forma interativa com os cartões de código, e os portões de todo bloco passaram.

#### Attachments

- None

### KB-491

- **Title:** Bloco 15 da GUI: o foco sobre alvos retidos
- **Status:** todo
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 7
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-489](#kb-489), Bloco 3 do contrato de plugins, Bloco 4 do contrato de plugins

#### Description

Pertence ao [KB-431](#kb-431). O bloco tira o foco do Dear ImGui: o navegador de foco lê os alvos das listas de exibição, teclas e ações seguem uma ordem escrita até o mapa de ações, e o anel de foco passa a ser o contorno estilizado do estado `focusVisible`.

Itens:

1. O `ui::FocusNavigator` lê os seus alvos das listas de exibição, com o `ui::TargetId` em vez do `ImGuiID`, e saem o `SetFocusID`, o `SetActiveID`, o `ClearActiveID`, o `SetKeyOwner` e o `SetKeyboardFocusHere`, com os estados `focused`, `focusVisible` e `focusWithin` para o estilo.
2. Teclas e ações vão para o nó com foco, os seus ancestrais e escopos, depois para o gerenciador de foco e depois para o mapa de ações, com as regras do `UiPlugin::getCapture`.
3. As partes dos tipos com vários alvos (segmentos, itens de rádio, abas, pontos do carrossel e partes de itens de coleção) viram partes de alvo.
4. O `focusMode` com `accessibility`, mantendo o `focusable`, o `autofocus`, o `focusScope`, o `focusWrap`, o `focusRing` e os vizinhos, e o anel de foco desenhado como o `outline` estilizado do estado `focusVisible`.
5. A rolagem até o alvo pela lista de exibição, através de áreas de rolagem e de coleções.
6. A pontuação por raios é avaliada contra o `FocusSearch` em fixtures de grade, diagonais e irregulares, e só entra onde ganha em toda fixture.

Testes: os `FocusTests` e os testes de foco compartilhados continuam verdes, e entram testes da ordem de roteamento, da área de jogo e dos itens carregados. Testes de UI com o teclado no player de desktop, com o gamepad no emulador do Android e com o controle remoto no simulador do tvOS.

Docs: a seção de foco de `docs/ui/ui.md` e `docs/lua-api/ui.md` para o `focusMode`.

Portões: os de todo bloco do plano.

#### Acceptance criteria

- [ ] O foco usa só alvos da lista de exibição, e nenhum código da UI chama `SetFocusID`, `SetActiveID`, `ClearActiveID`, `SetKeyOwner` ou `SetKeyboardFocusHere`.
- [ ] A ordem de roteamento de teclas e ações, a área de jogo e os itens carregados têm testes, e os testes de foco de antes continuam verdes.
- [ ] O foco funciona pelo teclado no desktop, pelo gamepad no emulador do Android e pelo controle remoto no simulador do tvOS, com testes de UI.
- [ ] Os portões de todo bloco passaram, e os docs descrevem o `focusMode` e o anel de foco estilizado.

#### Attachments

- None

### KB-492

- **Title:** Bloco 16 da GUI: overlays e o posicionamento dos popups
- **Status:** todo
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 6
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-485](#kb-485), [KB-491](#kb-491)

#### Description

Pertence ao [KB-431](#kb-431) e fecha as partes de popups do [KB-435](#kb-435). O bloco tira os popups do Dear ImGui e os põe na camada de overlays, com um posicionamento que respeita a área útil (a área segura menos o teclado menos uma margem), regras claras para fechar e linhas com a altura de um alvo de toque.

Itens:

1. O `ui::OverlayCollector`, o `Component::collectOverlays` e a camada de overlays da pilha.
2. O `ui::PopupPlacement` com a área útil, inversões de lado, deslocamentos e limites.
3. As listas do `combo`, os menus do `menuButton`, o `contextMenu`, as dicas, o seletor de cor do `colorField` e o `PopupList` portados, sem `OpenPopup` e `BeginPopup`, cada um com as suas partes e com `appear` e `disappear` nos temas embutidos.
4. As regras de fechar: um toque fora fecha e é consumido, o cancelar fecha o overlay do topo e o foco volta para onde estava.
5. As linhas dos popups têm pelo menos o `controlHeight`, como o [KB-435](#kb-435) pede.

Testes em `engine/tests/ui/` e `engine/lua/tests/ui/`: cada lado, inversão, deslocamento e limite do posicionamento, inclusive com o teclado aberto num celular, cada tipo de overlay, e testes de alocação de uma dica e de um menu que abrem pela segunda vez. Os defeitos de popups do [KB-435](#kb-435) são reproduzidos por testes que falham antes da correção.

Demonstração: o teste `GUI-046` (Popups at the edges), ou o próximo código livre da categoria, mostra combos, menus e dicas perto de cada borda e de cada canto, com o teclado aberto, e o cartão de código.

Docs: a seção de overlays de `docs/ui/ui.md` e `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano.

#### Acceptance criteria

- [ ] Combos, menus, menus de contexto, dicas, o seletor de cor e o `PopupList` abrem na camada de overlays, e nenhum código da UI chama `OpenPopup` ou `BeginPopup`.
- [ ] Os popups ficam dentro da área útil em toda borda e com o teclado aberto, e as suas linhas têm pelo menos o `controlHeight`, com testes que falham antes da correção.
- [ ] Uma dica e um menu que abrem pela segunda vez não alocam, conferido pelo `test::AllocationTracker`.
- [ ] O teste `GUI-046` mostra os popups nas bordas de forma interativa com o cartão de código, e os portões de todo bloco passaram.

#### Attachments

- None

### KB-493

- **Title:** Bloco 17 da GUI: apresentações e mensagens nas camadas da GUI própria
- **Status:** todo
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 7
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-492](#kb-492), Bloco 3 do contrato de plugins, Bloco 4 do contrato de plugins

#### Description

Pertence ao [KB-431](#kb-431). O bloco tira do Dear ImGui as apresentações, as mensagens, os diálogos, as janelas e as transições da navegação, e reparte o desenho das GUIs que hoje fica no `UiPlugin` num `ui::GuiHost`. Depois deste bloco só os campos de texto e as janelas de depuração moram na `ui::ImGuiLayer`.

Itens:

1. A `ui::PresentationView` desenha sheets, covers, diálogos, drawers e popovers na camada de apresentações, com o fundo, a superfície, a seta e o grabber como partes estilizadas e os arrastes como membros da arena.
2. Uma apresentação modal deixa as camadas abaixo inertes e estaciona o foco delas, como hoje, sem uma janela do Dear ImGui própria.
3. A `ui::MessageView` desenha cada pilha de mensagens na camada de mensagens, mantendo as prioridades, as pausas e os anúncios.
4. O `dialog` e o `window` viram overlays e painéis flutuantes, e saem o `Begin` e as janelas do Dear ImGui das GUIs.
5. As transições do `NavigationStack` e o desenho das telas que entram e saem (`drawLeaving`, `drawAbove`, `drawUnder` e `drawCurrent`) viram replays das GUIs das telas, com os elementos compartilhados do bloco 9.
6. O `UiPlugin::drawGuis`, o `drawPresented`, o `drawScreenGui`, o `beginWindow` e o `drawSafeArea` vão para o `ui::GuiHost`, e o `beginWindow` sai do cabeçalho público.

Testes: os testes de navegação, de apresentação e de mensagens continuam verdes, e entram o voltar do sistema por todas as camadas e testes de alocação de um sheet que vai para um detent. Testes de UI de apresentações e mensagens no simulador do iOS e no emulador do Android.

Docs: `docs/ui/navigation.md`.

Portões: os de todo bloco do plano, e a matriz completa do CI no fim deste bloco, que fecha o terceiro grupo.

#### Acceptance criteria

- [ ] Apresentações, mensagens, diálogos, janelas e transições da navegação desenham nas camadas da GUI própria, sem janelas do Dear ImGui, e só os campos de texto e as janelas de depuração ficam na `ui::ImGuiLayer`.
- [ ] O voltar do sistema passa por todas as camadas na ordem certa, com testes, e os testes de navegação, apresentação e mensagens continuam verdes.
- [ ] Um sheet que vai para um detent não aloca, conferido pelo `test::AllocationTracker`, e os testes de UI de apresentações e mensagens passam no simulador do iOS e no emulador do Android.
- [ ] O `beginWindow` saiu do cabeçalho público, o desenho das GUIs mora no `ui::GuiHost`, e os portões de todo bloco e a matriz completa do CI passaram.

#### Attachments

- None

### KB-494

- **Title:** Bloco 18 da GUI: campos de texto sobre o documento com preenchimento automático e edição por toque
- **Status:** todo
- **Type:** improvement
- **Priority:** critical
- **Complexity:** 9
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-488](#kb-488), [KB-493](#kb-493)

#### Description

Pertence ao [KB-431](#kb-431) e fecha os defeitos de campos de texto do [KB-435](#kb-435), cujas partes de popups vêm no bloco 16 e de painéis e layout no bloco 20. O bloco tira os campos de texto do Dear ImGui e os põe sobre o `text::Document` do bloco 12, com a vista, a edição, a sessão com o texto nativo de cada plataforma, os tipos de conteúdo com o preenchimento automático e os formulários, as alças de seleção, a lupa, o menu de edição do sistema e o desvio do teclado que acompanha a animação dele.

Itens:

1. A `ui::TextView`, que amplia o `TextFieldLayout` com cursores divididos, layouts por linha, segredos desenhados como pontos e as partes `text`, `placeholder`, `caret`, `selection` e `composition`.
2. A `ui::TextEditing` com digitar, apagar, mover, selecionar pelo teclado, pelo mouse e pelo toque, a área de transferência, e desfazer e refazer pela `text::History`.
3. A `ui::TextSession` aplica as edições nativas como transações com a regra de revisão, e entrega documentos longos à plataforma como uma janela de parágrafos com deslocamentos mapeados.
4. O `textField`, o `secretField`, o `textArea`, o `filterField` e o `numberField` portados, e saem o `ui::TextEditor`, o `InputText` e o `GetInputTextState`.
5. O `contentType` e o tipo `form`: a sessão de texto entrega o tipo de conteúdo ao `textContentType` nas plataformas da Apple, aos `autofillHints` no Android e ao `autocomplete` na web, e um formulário agrupa os seus campos para os gerenciadores de senhas e os confirma no envio (`AutofillManager.commit` no Android, o envio do formulário dos inputs escondidos na web e o pedido de salvar das plataformas da Apple).
6. Alças de seleção por toque e a lupa desenhadas pela engine, e o menu de edição do sistema pelo `UIEditMenuInteraction` no iOS e no iPadOS e pelo `ActionMode` flutuante no Android, através do `platform::TextInput`, com as ações do menu voltando como comandos.
7. O desvio do teclado acompanha o teclado enquanto ele anima, com a curva e a duração do sistema: as notificações do teclado e o `keyboardLayoutGuide` nas plataformas da Apple, o `WindowInsetsAnimationCompat` no Android, e o `visualViewport` e o `navigator.virtualKeyboard` com `overlaysContent` nos navegadores que o têm.
8. Os defeitos do [KB-435](#kb-435) com o `textArea` (o toque não começa a editar e o foco se perde ao rolar) são reproduzidos em testes de UI no simulador do iOS, no emulador do Android e no navegador, e corrigidos no roteador e na sessão.

Testes: os `TextInputTests` dos dois programas e os `SharedTextInputTests` continuam verdes, e entram a composição (com japonês, chinês e coreano no simulador, no emulador e no navegador), a regra de revisão, a janela de texto, uma senha salva preenchida num formulário pelo preenchimento automático do simulador e do emulador, e testes de alocação da digitação e do piscar do cursor.

Demonstração: o teste `TXT-019` (Forms and autofill) mostra um formulário de login, um de cadastro com senha nova, um código vindo de mensagem e um formulário de endereço, e o teste `TXT-020` (Touch editing) mostra campos cujo texto se seleciona com as alças, a lupa e o menu de edição do sistema enquanto o teclado move o formulário, cada um com o seu cartão de código e com os próximos códigos livres da categoria.

Docs: `docs/ui/text-input.md`.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`.

#### Acceptance criteria

- [ ] Todo campo de texto edita sobre o `text::Document`, e o `ui::TextEditor`, o `InputText` e o `GetInputTextState` saíram.
- [ ] Os defeitos do `textArea` do KB-435 têm testes de UI que falham antes da correção e passam depois, no simulador do iOS, no emulador do Android e no navegador.
- [ ] O preenchimento automático preenche uma senha salva num formulário no simulador e no emulador, e as alças, a lupa e o menu de edição do sistema funcionam no iOS e no Android, com testes.
- [ ] O desvio do teclado acompanha a animação do sistema em cada plataforma, e a digitação e o piscar do cursor não alocam, conferido pelo `test::AllocationTracker`.
- [ ] Os testes `TXT-019` e `TXT-020` mostram cada capacidade de forma interativa com os cartões de código, e os portões de todo bloco e os sanitizers passaram.

#### Attachments

- None

### KB-495

- **Title:** Bloco 19 da GUI: acessibilidade a partir da lista de exibição
- **Status:** todo
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 7
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-489](#kb-489), [KB-494](#kb-494), Bloco 3 do contrato de plugins, Bloco 4 do contrato de plugins

#### Description

Pertence ao [KB-431](#kb-431) e entrega a parte de acessibilidade por provedores que veio do [KB-395](#kb-395). O bloco monta a árvore acessível da lista de exibição com ids de handles e partes, atualiza só o que mudou, entrega ao Android e à web registros binários em vez da árvore inteira em JSON e abre provedores de acessibilidade para camadas e, no bloco 25, para vistas nativas.

Itens:

1. Os elementos da `ui::AccessibilityTree` vêm da lista de exibição, com ids de handles e de partes.
2. A atualização é incremental, pelos elementos marcados como sujos, e o Android e a web recebem registros binários dos elementos que mudaram.
3. O deslocamento das áreas de rolagem vai como uma transformação da sua subárvore.
4. A propriedade `live`, mapeada para os anúncios de cada plataforma, e usada pelas mensagens.
5. Os campos expõem os trechos de texto com comprimentos de grafemas e começos de palavras, a seleção e as ações de definir a seleção e substituir o texto.
6. O `ui::AccessibilityProvider` para camadas, cujos elementos se enxertam sob a sua camada, e os pontos de enxerto que as vistas nativas usam no bloco 25.

Testes em `engine/tests/ui/`: ids, atualizações incrementais, trechos de texto, e testes de alocação de uma rolagem com a árvore ligada. Testes de UI com os elementos do VoiceOver no simulador do iOS e os nós do TalkBack no emulador do Android, e a categoria `accessibility` do projeto de testes.

Demonstração: o teste `ACC-004` (Live regions and text), ou o próximo código livre da categoria, mostra um campo cujo texto um leitor de tela lê por caractere, palavra e linha, e um status que anuncia de forma educada ou assertiva, com o cartão de código.

Docs: a seção de acessibilidade de `docs/ui/ui.md`.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`.

#### Acceptance criteria

- [ ] A árvore acessível vem da lista de exibição, atualiza só o que mudou, e o Android e a web recebem registros binários em vez de JSON.
- [ ] Um plugin enxerta elementos acessíveis pela sua camada com o `ui::AccessibilityProvider`, com testes.
- [ ] O `live`, os trechos de texto e as ações de seleção e de troca de texto funcionam no VoiceOver do simulador do iOS e no TalkBack do emulador do Android, com testes de UI.
- [ ] Uma rolagem com a árvore ligada não aloca, conferido pelo `test::AllocationTracker`.
- [ ] O teste `ACC-004` mostra as regiões vivas e a leitura de texto com o cartão de código, e os portões de todo bloco e os sanitizers passaram.

#### Attachments

- None

### KB-496

- **Title:** Bloco 20 da GUI: painéis divididos e o contrato de layout
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 5
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-489](#kb-489), [KB-491](#kb-491)

#### Description

Pertence ao [KB-435](#kb-435) e fecha o [KB-435](#kb-435), cujas partes de popups vieram no bloco 16 e cujos defeitos de campos de texto vieram no bloco 18. O bloco dá ao `splitter` vários painéis redimensionáveis por arraste e por toque, com tamanhos mínimos e o modo de painel único em telas compactas, e escreve o contrato de layout com testes.

Itens:

1. O `splitter` com N painéis, `sizes`, `minSizes`, `axis`, `collapse` e `handle`, em `engine/src/ui/components/containers/Splitter.cpp`. A propriedade `sizes` substitui o `ratio`, para uma propriedade só dimensionar todos os painéis, e quem usa o `ratio` passa para ela no mesmo bloco: `samples/tests/source/categories/interface/containers.lua`, `engine/lua/tests/ui/ComponentTests.cpp` e `samples/tests/README.md`.
2. As alças com uma área de toque de pelo menos um alvo de toque, como membros da arena, uma pega visível para o toque estilizada como a parte `handle`, o foco e as setas como hoje, e o evento `resize` com os tamanhos.
3. Abaixo da largura compacta o `splitter` fica com um painel só, e a troca de painel passa pela pilha de navegação da área ou por abas.
4. O contrato de layout em `docs/ui/ui.md`: recortes aninhados, área segura, áreas de rolagem aninhadas, o espaço do teclado e as apresentações modais como sheets em telas compactas.

Testes em `engine/tests/ui/` e `engine/lua/tests/ui/`: cada regra do contrato de layout e o `splitter` em áreas estreitas e largas.

Demonstração: o teste `GUI-047` (Split panes), ou o próximo código livre da categoria, mostra três painéis, o recolhimento e as alças de toque, com o cartão de código.

Docs: `docs/lua-api/ui.md` para o `ui.splitter`, e o contrato de layout em `docs/ui/ui.md`.

Portões: os de todo bloco do plano.

#### Acceptance criteria

- [ ] O `splitter` tem N painéis redimensionáveis por mouse, toque, foco e setas, com tamanhos mínimos e o modo de painel único em telas compactas, em C++ e em Lua, com testes.
- [ ] O `ratio` saiu, e todo uso no repositório passou para `sizes`.
- [ ] Cada regra do contrato de layout está escrita em `docs/ui/ui.md` e tem um teste.
- [ ] O teste `GUI-047` mostra os painéis divididos de forma interativa com o cartão de código, os portões de todo bloco passaram e o KB-435 tem todos os critérios conferidos.

#### Attachments

- None

### KB-497

- **Title:** Bloco 21 da GUI: arrastar e soltar
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 6
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-489](#kb-489), [KB-492](#kb-492)

#### Description

Pertence ao [KB-431](#kb-431) e entrega os contêineres com arrastar e soltar que o [KB-437](#kb-437) pede. O bloco tira o arrastar e soltar do Dear ImGui e o faz com uma sessão própria, com cargas tipadas e prévias na camada de arraste, iniciada por mouse, dedo, gamepad, controle remoto e leitor de tela.

Itens:

1. A `ui::DragSession` com cargas tipadas, prévias na camada de arraste, a origem e o alvo, e os estados `dragging` e `dropTarget` para o estilo.
2. As propriedades de nó `draggable` e `accepts` e os eventos `dragEnter`, `dragOver`, `dragLeave` e `drop`.
3. O arraste começa com o mouse depois do limite, com um dedo depois de um toque longo na arena, com um gamepad ou um controle remoto carregando o item com foco, e pelas ações dos leitores de tela.
4. As áreas de rolagem sob um arraste rolam perto das pontas.
5. O `slotGrid`, as linhas arrastáveis da `list` e o levantar da `collection` portados, e saem o `BeginDragDropSource`, o `SetDragDropPayload` e o `AcceptDragDropPayload`.

Testes nos dois programas: um arraste por cada dispositivo e um soltar que o alvo recusa.

Demonstração: o teste `GUI-048` (Drag and drop), ou o próximo código livre da categoria, mostra listas, uma grade e uma lixeira como alvo, com o cartão de código.

Docs: a seção de arrastar e soltar de `docs/ui/ui.md` e `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano.

#### Acceptance criteria

- [ ] Arrastar e soltar funciona com mouse, toque, gamepad, controle remoto e leitor de tela, em C++ e em Lua, com testes de cada dispositivo e de um soltar recusado.
- [ ] Nenhum código da UI chama `BeginDragDropSource`, `SetDragDropPayload` ou `AcceptDragDropPayload`.
- [ ] O teste `GUI-048` mostra o arrastar e soltar de forma interativa com o cartão de código, e os portões de todo bloco passaram.

#### Attachments

- None

### KB-498

- **Title:** Bloco 22 da GUI: as janelas de depuração na GUI própria
- **Status:** todo
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 6
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-494](#kb-494), [KB-495](#kb-495), Bloco 6 do contrato de plugins

#### Description

Pertence ao [KB-437](#kb-437), cujas versões básicas da grade de dados, da tabela em árvore e do gráfico nascem aqui, e ao [KB-431](#kb-431), que pede as janelas de depuração na GUI própria. O bloco refaz as janelas de depuração da engine com a GUI própria, então a `ui::ImGuiLayer` fica vazia. Espera o bloco 6 do contrato de plugins, porque as janelas e os desenhos de depuração são serviços de `haylen.debug`.

Itens:

1. Os tipos básicos `dataGrid` (colunas, ordenação e linhas virtualizadas) e `treeTable` (expandir e recolher) sobre o núcleo das coleções, suficientes para as janelas de depuração.
2. O tipo básico `chart`, com linhas e barras de dados ao vivo.
3. O tema de depuração, e o `debug::DebugWindow` vira uma GUI da camada de depuração, com a barra de título, o arraste, a área segura e a rolagem por dedo.
4. A janela de estatísticas (`OverlayWindow`) refeita com `dataGrid` e `chart`.
5. O inspetor (`InspectorWindow`) refeito com `treeTable` e as propriedades do registro de tipos.
6. O `SelectionOverlay` refeito como um tipo do plugin de depuração que pinta com o pintor e toma o ponteiro pela arena.

Testes: os `InspectorWindowTests`, os `StatsTests` e os `HotReloadTests` continuam verdes, ajustados para as janelas novas, e os tipos `dataGrid`, `treeTable` e `chart` ganham testes próprios.

Docs: `docs/tools/developer-tools.md` e `docs/lua-api/debug.md`.

Portões: os de todo bloco do plano.

#### Acceptance criteria

- [ ] A janela de estatísticas, o inspetor e a seleção de depuração rodam na GUI própria em toda plataforma, com o visual escuro e translúcido de hoje.
- [ ] Os tipos `dataGrid`, `treeTable` e `chart` básicos existem em C++ e em Lua, com testes.
- [ ] A `ui::ImGuiLayer` não guarda mais nada.
- [ ] Os portões de todo bloco passaram, e os docs das ferramentas de desenvolvimento descrevem as janelas novas.

#### Attachments

- None

### KB-499

- **Title:** Bloco 23 da GUI: a remoção do Dear ImGui
- **Status:** todo
- **Type:** refactor
- **Priority:** critical
- **Complexity:** 6
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-496](#kb-496), [KB-497](#kb-497), [KB-498](#kb-498), Bloco 6 do contrato de plugins

#### Description

Pertence ao [KB-431](#kb-431) e fecha o [KB-431](#kb-431) na parte que os critérios de aceite dele pedem: o Dear ImGui fora do núcleo, do SDK e dos binários, todos os componentes e janelas de depuração no backend próprio e um plugin que traz uma GUI imediata pela interface pública. As capacidades gerais da descrição do [KB-431](#kb-431) que vêm depois, as superfícies, as ferramentas da GUI e os componentes em Lua, seguem nos blocos 30, 39 e 40. O `haylen.imgui` sai sem substituto no repositório, e um plugin pode trazer um, como o dono decidiu.

Itens:

1. Saem a `ui::ImGuiLayer`, o `ui::Backend`, o `ImGuiConfig.hpp`, o `ImGuiAssert.hpp`, o `ImGuiConverter.hpp`, o `ImGuiFontLoader` e todo include de `imgui.h` (os arquivos da seção 18 do estudo), inclusive em `TrueTypeFont.hpp`, `EmbeddedFiles.hpp`, `SharedTextInput.hpp`, `FontFuzzer.cpp`, `ComponentFixture.hpp` e `UiFixture`.
2. Sai o `haylen.imgui`: `engine/lua/src/ui/ImGuiBinding.*`, o seu registro no `UiModule`, `docs/lua-api/imgui.md` e as suas linhas nos índices, e a seção da janela imediata de `samples/tests/source/categories/interface/scroll-bars.lua`. O `GUI-028` mantém os seus outros componentes, e o `GUI-027` (`custom-gui.lua` com `immediate.lua`) fica e continua provando que uma GUI imediata não precisa de nada da GUI da engine.
3. Saem o pacote, o alvo `haylen-imgui`, as definições `IMGUI_*`, o patch `imgui-key-repeats.patch` e a sua documentação de `engine/cmake/haylen-dependencies.cmake`, `engine/CMakeLists.txt`, `haylen-install.cmake`, `haylen-config.cmake.in` e `haylen-framework.cmake`, então nenhum SDK instala um cabeçalho do Dear ImGui.
4. Um plugin de teste em `engine/tests/` com uma GUI imediata pequena que entra só por `ui::Layer`, `ui::TextInputSession`, `ui::AccessibilityProvider` e `Renderer2D` e prova, só com cabeçalhos públicos, captura de ponteiro, teclas, texto nativo, desenho, `isAnimating` e acessibilidade.
5. Os testes da ferramenta que citam o Dear ImGui: `tools/tests/repository/test_boundary_entries.py`, `test_engine_messages.py`, `test_source_layout.py` e `tools/tests/platforms/apple/apple_fixture.py`, e uma verificação em `tools/tests/repository/test_dependencies.py` ou em `test_layer_isolation.py` que falha em qualquer arquivo da engine que cite o Dear ImGui, e o teste do repositório que o [KB-395](#kb-395) pede, que falha num cabeçalho público que inclui um cabeçalho de terceiros fora da lista permitida.
6. O `AGENTS.md` descreve o runtime como ele é, reescrevendo as linhas sobre curvas desenhadas por callbacks da lista de desenho do Dear ImGui, o dedo segurado longe do Dear ImGui, as GUIs que dividem uma janela do Dear ImGui, apresentações e mensagens em janelas do Dear ImGui, nós da UI que nomeiam itens do Dear ImGui, as barras do `haylen.imgui`, os passos de rolagem do Dear ImGui, os apps que nunca incluem o backend do Dear ImGui e as fontes lidas pelo `ui::ImGuiFontLoader`, e acrescentando o modelo de estilo, o ponto de extensão das camadas e as pastas novas de `haylen::ui`.
7. Os docs que citam o Dear ImGui: `docs/2d/graphics.md`, `docs/core/architecture.md`, `docs/graphics/text.md`, `docs/lua-api/README.md`, `docs/lua-api/ui.md`, `docs/tools/api-policy.md`, `docs/tools/build.md`, `docs/tools/embedding.md`, `docs/tools/testing.md`, `docs/ui/README.md`, `docs/ui/navigation.md`, `docs/ui/text-input.md`, `docs/ui/ui.md` e o `README.md` principal se ele o citar.
8. Todo SDK é construído (`haylen sdk build` para Apple, Android, web e desktop) junto com `haylen engine consumers`, e os manifestos dos SDKs, as árvores instaladas e os binários são conferidos sem cabeçalho nem símbolo do Dear ImGui.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`, a matriz completa do CI e capturas de todas as categorias do projeto de testes antes e depois da linha inteira, que fecha o quarto grupo.

#### Acceptance criteria

- [ ] Nenhum cabeçalho, símbolo, alvo do CMake ou patch do Dear ImGui fica no núcleo, no SDK ou nos binários, conferido em todo SDK e em `haylen engine consumers`, e uma verificação do repositório falha num arquivo da engine que o cite.
- [ ] O plugin de teste traz uma GUI imediata só pelos cabeçalhos públicos e prova ponteiro, teclas, texto nativo, desenho, `isAnimating` e acessibilidade.
- [ ] O `haylen.imgui` saiu com a sua referência e as suas linhas nos índices, e o `GUI-027` continua passando.
- [ ] O `AGENTS.md` e os docs descrevem a GUI própria no presente, sem citar o Dear ImGui.
- [ ] Os portões de todo bloco, os sanitizers e a matriz completa do CI passaram, e as capturas de todas as categorias ficaram iguais antes e depois da linha, fora as mudanças pedidas.

#### Attachments

- None

### KB-500

- **Title:** Bloco 24 da GUI: quadros de plugins na GPU sem cópia
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 8
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** Bloco 10 do contrato de plugins

#### Description

Pertence ao [KB-459](#kb-459) e é a base das vistas nativas em modo `stream` e `texture` e das vistas de vídeo do bloco 38. O bloco faz os streams de vídeo dos plugins aceitarem os buffers de GPU da própria plataforma, importados como texturas sem cópia em cada dispositivo de GPU. Espera o bloco 10 do contrato de plugins, porque os pushes e o registro de vistas de cada linguagem são entradas do contrato.

Itens:

1. O `platform::VideoStream` aceita quadros dos buffers de GPU da plataforma ao lado dos quadros de CPU de hoje, guardando o quadro mais novo e a sua fence, em `engine/include/haylen/platform/VideoStream.hpp`.
2. Cada dispositivo de GPU importa esses quadros como texturas sem cópia, em `engine/src/gpu/<api>/`: `CVPixelBuffer`s com IOSurface pelo `CVMetalTextureCache` no Metal, `AHardwareBuffer`s pelo `VK_ANDROID_external_memory_android_hardware_buffer` no Vulkan e pelo `EGLImage` no OpenGL ES, `VideoFrame`s pelo `importExternalTexture` no WebGPU e pelo `texImage2D` no WebGL2, handles compartilhados do Direct3D 11 no Direct3D 12 e 11 e pelo `VK_KHR_external_memory_win32` no Vulkan, e DMA-BUFs pelo `VK_EXT_external_memory_dma_buf` e pelo `EGL_EXT_image_dma_buf_import` no Linux.
3. Os pushes nas APIs de plugin: `push(pixelBuffer:)` de buffers com IOSurface no `HaylenVideoStream`, `push(hardwareBuffer, fence)` no stream do Android, `push(videoFrame)` sem a cópia pelo canvas na web, e `pushGpuFrame` do `HaylenNativeApi` com um handle compartilhado ou um DMA-BUF.
4. As capacidades do `gpu::Device` dizem que tipos de buffer cada dispositivo importa, e um push de um tipo que o dispositivo não importa responde com um erro claro que nomeia o tipo e a API gráfica.
5. O plugin de demonstração `samples/tests/plugins/native-demo` transmite a câmera ou uma animação gerada como quadros de GPU em toda plataforma.

Testes: a importação nos testes de GPU de cada dispositivo com um buffer feito pelo teste, um quadro enviado de outra thread que o quadro seguinte da engine mostra, e um teste de alocação de um quadro de stream depois de aquecido.

Demonstração: o teste `VID-002` (Frames without a copy), ou o próximo código livre da categoria de vídeo, mostra o stream do plugin de demonstração em resolução cheia com o tempo do quadro e a contagem de cópias, com o cartão de código.

Docs: a seção de streams de `docs/platform/plugins.md` e `docs/lua-api/platform.md`.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`, e as capturas da categoria de vídeo.

#### Acceptance criteria

- [ ] Cada dispositivo de GPU importa sem cópia os buffers da sua plataforma, com testes nos testes de GPU de cada dispositivo, e responde com erro claro a um tipo que não importa.
- [ ] O plugin de demonstração envia quadros de GPU pelo push de cada linguagem em toda plataforma.
- [ ] Um quadro de stream não aloca depois de aquecido, conferido pelo `test::AllocationTracker`.
- [ ] O teste `VID-002` mostra o stream sem cópia com a contagem de cópias e o cartão de código, e os portões de todo bloco e os sanitizers passaram.

#### Attachments

- None

### KB-501

- **Title:** Bloco 25 da GUI: o nó das vistas nativas com o serviço da plataforma e o compositor
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 8
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-495](#kb-495), [KB-499](#kb-499), [KB-500](#kb-500), Bloco 10 do contrato de plugins

#### Description

Pertence ao [KB-459](#kb-459). O bloco cria a parte da engine que todas as plataformas usam para mostrar uma vista nativa de um plugin dentro da GUI: o tipo `nativeView`, o serviço `platform::NativeViews` de cada plataforma e o compositor que separa o conteúdo da GUI que fica por cima de cada vista. A vista nativa segue o nó no layout, na rolagem, no recorte, na transparência e nas camadas, nos modos `layered`, `texture` e `stream` da seção 17 do desenho, e onde uma plataforma não permite um modo a API responde `unsupported` com o motivo, como o dono decidiu.

Itens:

1. O `platform::NativeViews`, instalado por capacidade pelo `port::Services` e respondido pelo `platform::Services` onde a plataforma não o tem, com `create`, `update(id, Frame)`, `setParams`, `focus`, `remove` e os eventos de pronto, de falha, de tamanho preferido, de foco e os do próprio plugin, em `engine/include/haylen/platform/NativeViews.hpp`, e o seu contrato de ports em `engine/include/haylen/port/`, subindo o `port::Contract::kVersion`.
2. O tipo `nativeView` (`ui::NativeView`) com `plugin`, `view`, `params`, `mode`, `interaction`, `exclusive`, `fit`, `focusable`, um filho de placeholder, o `node:call(method, params)` pela ponte com o id da vista e o evento `nativeEvent`, em `engine/src/ui/native/`.
3. O `ui::NativeViewCompositor`: as faixas de conteúdo da GUI sobre cada vista nativa, tiradas da lista de exibição e limitadas pelo número de vistas, o quadro de cada vista (retângulo, recorte, opacidade, transformação e visibilidade), as regiões de toque do conteúdo por cima dela, e a regra das vistas `exclusive`, que nada cobre, com um log de desenvolvimento do nó que cobriria uma.
4. As faixas são reproduzidas em canvases de overlay que o serviço da plataforma oferece, pelas várias superfícies em que todo dispositivo de GPU desenha, e o canvas base fica com todo o resto.
5. A vista nativa de um nó sobrevive às reconstruções pela chave, uma célula reciclada entrega à sua vista o `onUpdate`, vistas cujos nós saem da área visível recebem `onVisibility(false)`, e as vistas saem quando o nó desmonta ou o owner acaba.
6. As vistas `stream` funcionam em toda plataforma: o nó desenha o quadro mais novo do seu stream com todo estilo e efeito, e os eventos de ponteiro, de tecla e de texto chegam ao plugin nas coordenadas da vista.
7. Um `platform::NativeViews` falso do host headless em `engine/tests/support/`, que grava os quadros.

Testes: faixas calculadas para vistas sobrepostas e separadas, regiões de toque acima de uma vista, vistas `exclusive` mantidas livres, o tempo de vida através da reconstrução, da reciclagem, do esconder e do desmontar, o `fit = 'content'` com um tamanho que chega depois, e testes de alocação de uma lista com vistas nativas que rola.

Demonstração: o teste `PLG-026` (Native view placeholder and streams), ou o próximo código livre da categoria de plugins, mostra uma vista `stream` do plugin de demonstração com cantos arredondados, uma sombra e um filtro dentro de uma lista que rola em toda plataforma, e o placeholder onde um tipo de vista falta, com o cartão de código.

Docs: um guia novo, `docs/ui/native-views.md` (os modos, o nó, a interface de plugins e a tabela de limites), listado em `docs/ui/README.md`, `docs/platform/plugins.md` (o registro em cada linguagem), `docs/platform/ports.md` (o serviço dos ports) e `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`, e as capturas da categoria de plugins.

#### Acceptance criteria

- [ ] O tipo `nativeView`, o serviço `platform::NativeViews` com o seu contrato de ports e o `ui::NativeViewCompositor` existem em C++ e em Lua, e uma plataforma sem o serviço mostra o placeholder e responde `unsupported` com o motivo.
- [ ] O compositor, as regiões de toque, as vistas `exclusive` e o tempo de vida das vistas têm testes sobre o serviço falso do host headless.
- [ ] Uma lista com vistas nativas que rola não aloca, conferido pelo `test::AllocationTracker`.
- [ ] O teste `PLG-026` mostra uma vista `stream` com estilos e efeitos em toda plataforma, com o cartão de código.
- [ ] O guia `docs/ui/native-views.md` existe com um exemplo completo, e os portões de todo bloco e os sanitizers passaram.

#### Attachments

- None

### KB-502

- **Title:** Bloco 26 da GUI: vistas nativas nas plataformas da Apple
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 8
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-501](#kb-501)

#### Description

Pertence ao [KB-459](#kb-459). O bloco implementa as vistas nativas no iOS, iPadOS, tvOS, visionOS, Mac Catalyst e macOS no modo `layered`, com a GUI por cima e por baixo de cada vista em qualquer ordem, o recorte de qualquer forma, a opacidade, a transformação e a sincronia exata com o quadro da GUI pela transação do Core Animation.

Itens:

1. O `platform::NativeViews` para UIKit e AppKit em `engine/src/platform/apple/`: um contêiner por vista acima da vista da engine, e o `HaylenViews` com `register` e o `HaylenViewRequest` em `engine/include/haylen/platform/apple/HaylenPlugin.h`, em Swift 6 com o main actor.
2. Cada contêiner é recortado, esmaecido e transformado por uma máscara `CAShapeLayer` com o caminho do recorte, pelo `alpha` e pela transformação da camada, e posto em pixels inteiros.
3. Camadas `CAMetalLayer` de overlay vindas de um pool para as faixas, no tamanho de cada faixa, e tudo apresentado numa só `CATransaction` com `presentsWithTransaction` e uma espera até o agendamento enquanto há vistas nativas na tela, voltando ao present simples quando não há nenhuma.
4. O `hitTest:withEvent:` do contêiner recusa as regiões de toque publicadas, um reconhecedor de gestos com `cancelsTouchesInView` faz o modo `cooperative` com as áreas de rolagem da GUI, e existem os modos `nativeFirst` e `none`.
5. Os contêineres se enxertam nos elementos acessíveis da vista da engine nos seus nós, e o foco entra e sai deles: first responder, `UIFocusGuide` e `shouldUpdateFocusInContext` no iPadOS, no Mac Catalyst e no tvOS, o key view loop no macOS, e o fim do campo de texto nativo da GUI quando uma vista toma o teclado.
6. Uma vista de mapa (`MKMapView`) e uma vista web (`WKWebView`) no plugin de demonstração, cada uma um tipo de vista com chamadas e eventos.

Testes de UI no simulador do iOS, no simulador do tvOS, no Mac Catalyst e no macOS: um mapa numa lista que rola cujo quadro bate com o nó em cada quadro de um fling (lido dos quadros de acessibilidade e de uma captura da janela), um menu da GUI sobre o mapa que toma os seus toques, um arraste a partir do mapa que rola a lista em `cooperative` e move o mapa em `nativeFirst`, a ordem do VoiceOver entre a GUI e a vista web, e o controle remoto levando o foco para dentro e para fora de uma vista no tvOS.

Medida: o tempo de quadro com e sem vistas nativas no iPhone e na Apple TV do dono, pela espera até o agendamento na main thread.

Demonstração: o teste `PLG-027` (Native views in a list) mostra uma lista com um mapa, uma página web e o stream da câmera com cartões da GUI, um toast e um menu por cima deles, recortes arredondados e sombras, e uma troca de `interaction`, e o teste `PLG-028` (Focus and keys in native views) mostra campos da página web e da GUI entre os quais o Tab, as setas e o controle remoto movem o foco, cada um com o seu cartão de código, com os próximos códigos livres da categoria e rodando primeiro nas plataformas da Apple.

Docs: as seções da Apple em `docs/ui/native-views.md` e em `docs/platform/plugins.md`.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`.

#### Acceptance criteria

- [ ] Uma vista nativa de um plugin segue o seu nó no mesmo quadro da GUI no layout, na rolagem, no recorte, na opacidade, na transformação e nas camadas, em cada plataforma da Apple, com testes de UI.
- [ ] Toque, foco, teclado, controle remoto e VoiceOver chegam à vista nativa e voltam para a GUI do jeito certo, com testes de UI.
- [ ] O tempo de quadro com e sem vistas nativas está medido no iPhone e na Apple TV do dono.
- [ ] Os testes `PLG-027` e `PLG-028` rodam nas plataformas da Apple com os cartões de código, e os portões de todo bloco e os sanitizers passaram.

#### Attachments

- None

### KB-503

- **Title:** Bloco 27 da GUI: vistas nativas no Android
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 9
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-501](#kb-501)

#### Description

Pertence ao [KB-459](#kb-459). O bloco implementa as vistas nativas no Android com o modo `texture`, em que a vista desenha num buffer que a engine mostra como textura com qualquer efeito, e o modo `layered`, que no Android 14 e posteriores apresenta pelas transações de `SurfaceControl` enquanto há vistas nativas na tela, para ficar no mesmo quadro da GUI, como o dono decidiu. No Android 8.1 a 13 uma vista `layered` segue a GUI um quadro depois e nada da GUI desenha por cima dela, o que fica documentado.

Itens:

1. O `platform::NativeViews` do Android em `engine/src/platform/android/` e em `engine/platform/android/haylen/src/main/java/dev/haylen/`: um `HaylenNativeViewHost` por vista no layout da activity, o `HaylenViews` com `register` e o `HaylenViewRequest` no contexto do plugin, com as funções JNI em `AndroidJniExports.cpp` e as regras de keep em `consumer-rules.pro`.
2. O modo `texture`: o host redireciona o seu desenho para a superfície de um `AImageReader` feito com `AImageReader_newWithUsage` e uso de amostragem na GPU, e a thread do quadro importa o `AHardwareBuffer` mais novo pelo caminho do bloco 24, com a transformação do próprio host para toques e acessibilidade baterem.
3. Descendentes `SurfaceView` e `TextureView` são detectados na criação e quando a hierarquia muda, e a vista passa para `layered` sem ser criada de novo.
4. O modo `layered`: o host recorta com `setClipToOutline` e um `ViewOutlineProvider`, e com `Outline.setPath` a partir do Android 13, esmaece com `setAlpha` e transforma com a sua própria escala, rotação e translação.
5. No Android 14 e posteriores, enquanto há vistas `layered` na tela, a engine apresenta os seus quadros como buffers de transações de `SurfaceControl` juntadas pelo `ASurfaceTransaction_fromJava` com o `applyTransactionOnDraw`, com um `SurfaceControl` de overlay acima das vistas para as faixas. Abaixo do Android 14 a swap chain continua, os hosts se movem depois do quadro e nenhuma faixa desenha sobre vistas `layered`.
6. O `dispatchTouchEvent` recusa as regiões de toque publicadas, o `onInterceptTouchEvent` intercepta arrastes além da tolerância no modo `cooperative`, o `requestDisallowInterceptTouchEvent` é respeitado, o host se enxerta pelo `AccessibilityNodeInfo.addChild(View)` e o foco volta pelo `focusSearch(View, int)`.
7. Uma vista de mapa desenhada pelo plugin de demonstração só com APIs da plataforma e uma `WebView` do Android no plugin de demonstração, para o `PLG-027` e o `PLG-028` rodarem no Android.

Testes de UI no emulador do Android nas APIs 27, 30 e na imagem mais nova: o quadro de uma vista contra o seu nó durante um fling nos dois modos, a troca para `layered` quando um `SurfaceView` aparece, o menu sobre a vista, os arrastes `cooperative` e `nativeFirst`, a ordem do TalkBack, o D-pad no Android TV entrando e saindo de uma vista, e o teclado de um campo da página web.

Docs: as seções do Android em `docs/ui/native-views.md` e em `docs/platform/plugins.md`, com os limites por versão do Android.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`.

#### Acceptance criteria

- [ ] Uma vista nativa segue o seu nó no Android nos modos `texture` e `layered`, no mesmo quadro da GUI no modo `texture` e no Android 14 e posteriores, com testes de UI nas APIs 27, 30 e na mais nova.
- [ ] Uma vista com `SurfaceView` passa para `layered` sozinha, e o modo `layered` abaixo do Android 14 responde e documenta os seus limites.
- [ ] Toque, foco, teclado, D-pad e TalkBack chegam à vista nativa e voltam para a GUI do jeito certo, com testes de UI.
- [ ] O `PLG-027` e o `PLG-028` rodam no Android, as regras de keep cobrem as classes novas, e os portões de todo bloco e os sanitizers passaram.

#### Attachments

- None

### KB-504

- **Title:** Bloco 28 da GUI: vistas nativas na web
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 8
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-501](#kb-501)

#### Description

Pertence ao [KB-459](#kb-459). O bloco implementa as vistas nativas na web como elementos do DOM no lugar do seu nó, com a GUI por cima e por baixo pelo WebGPU em vários canvases ou pelo canvas recortado do WebGL2, nos dois modos de hospedagem da página. O bloco começa provando cada caminho de apresentação no Chromium, no Firefox e no WebKit antes de construir sobre ele. Um frame de outra origem fica com os próprios arrastes, e o WebGL2 perde o conteúdo da GUI sob os pixels transparentes de uma vista, o que fica documentado.

Itens:

1. O `platform::NativeViews` no lado da página do runtime web (`engine/platform/web/haylen-page.js` e as suas classes): o invólucro do elemento dentro do DOM de acessibilidade no lugar do seu nó, o `context.views.register` para os módulos web dos plugins, e `clip-path`, `opacity` e `transform` a partir do quadro.
2. Com WebGPU, cada faixa desenha num `<canvas>` configurado com o mesmo `GPUDevice`, empilhado por `z-index` no contexto de empilhamento dos canvases.
3. Com WebGL2, um canvas acima dos elementos recorta a forma de cada vista nativa do conteúdo abaixo dela.
4. Elementos interceptadores com a forma das regiões de toque publicadas pelo `clip-path`, acima de cada elemento, a captura do modo `cooperative` com `setPointerCapture` para elementos da página, e sentinelas de foco antes e depois de cada elemento.
5. No modo Worker, as faixas desenham em objetos `OffscreenCanvas` e os seus `ImageBitmap`s vão com os quadros das vistas, que a página mostra por contextos `bitmaprenderer` e aplica na mesma tarefa.
6. Um `<iframe>` de uma página do projeto de testes e um mapa desenhado num canvas da página no módulo web do plugin de demonstração, para o `PLG-027` e o `PLG-028` rodarem no navegador.

Testes: verificações no Chromium, no Firefox e no WebKit pelos testes de navegador da ferramenta, nos dois modos de hospedagem e com WebGPU e WebGL2, do retângulo do elemento contra o seu nó durante uma rolagem, do menu sobre o elemento tomando os seus cliques, do Tab passando pelas sentinelas e da ordem de leitura do DOM de acessibilidade com o elemento no seu lugar.

Docs: as seções da web em `docs/ui/native-views.md` e em `docs/platform/plugins.md`, com os limites dos frames de outra origem e do WebGL2.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`.

#### Acceptance criteria

- [ ] Uma vista nativa segue o seu nó no navegador com WebGPU e WebGL2, nos modos de página e Worker, com verificações no Chromium, no Firefox e no WebKit.
- [ ] O conteúdo da GUI desenha por cima e por baixo dos elementos, e os menus sobre um elemento tomam os seus cliques, com testes.
- [ ] O Tab e o leitor de tela passam pelos elementos na ordem da GUI, com testes.
- [ ] O `PLG-027` e o `PLG-028` rodam no navegador, os limites estão documentados, e os portões de todo bloco e os sanitizers passaram.

#### Attachments

- None

### KB-505

- **Title:** Bloco 29 da GUI: vistas nativas no Windows e no Linux e todas as plataformas juntas
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 7
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-502](#kb-502), [KB-503](#kb-503), [KB-504](#kb-504)

#### Description

Pertence ao [KB-459](#kb-459) e fecha o [KB-459](#kb-459). O bloco implementa as vistas nativas no Windows por janelas filhas, com a GUI por cima pelo DirectComposition no Direct3D, dá ao Linux as vistas `stream` e roda as vistas nativas em todas as plataformas juntas. No Windows com Vulkan ou OpenGL nada da GUI desenha sobre uma vista nativa, o recorte não tem antialiasing e não há transformação, e no Linux uma vista `layered` responde `unsupported` com o motivo, o que fica documentado.

Itens:

1. O `platform::NativeViews` do Windows em `engine/src/platform/windows/`: o `registerView` do `HaylenNativeApi` devolve uma janela filha, recortada com `SetWindowRgn`, esmaecida com `WS_EX_LAYERED` e posta em pixels inteiros.
2. Com Direct3D 12 e 11, as faixas desenham num visual do DirectComposition com uma swap chain de composição no alvo mais alto da janela, e com Vulkan e OpenGL nenhuma faixa desenha sobre vistas nativas.
3. A janela filha fica no UI Automation pelo `UiaHostProviderFromHwnd` no elemento do nó, as regiões de toque publicadas são recusadas pela região da janela, e o foco volta quando a vista pede.
4. A biblioteca nativa do plugin de demonstração ganha uma janela filha própria no Windows e uma vista `stream` no Linux, para o `PLG-027` rodar lá, e o Linux responde `unsupported` com o motivo para vistas `layered`.
5. O manifesto do `PLG-027` e do `PLG-028` lista todas as plataformas, e os testes de UI de `samples/tests/ui-tests` os rodam no simulador do iOS, no emulador do Android, no navegador e no Windows.

Testes: o runner do Windows em `engine/tests/ui/windows` confere o retângulo da janela filha contra o seu nó durante uma rolagem e a faixa sobre ela com Direct3D, e o falso do host headless confere que o Vulkan e o OpenGL não desenham faixa.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`, a matriz completa do CI, que fecha o quinto grupo, e todos os testes de UI das vistas nativas nas máquinas do lote e nos aparelhos do AWS Device Farm.

Docs: as seções do Windows e do Linux em `docs/ui/native-views.md` e em `docs/platform/plugins.md`, a tabela final de limites, e o `AGENTS.md` com as vistas nativas da GUI, o serviço dos ports e o plugin de demonstração.

#### Acceptance criteria

- [ ] Uma vista nativa de um plugin segue o seu nó no Windows com a GUI por cima no Direct3D, e o Linux mostra vistas `stream` e responde `unsupported` com o motivo para vistas `layered`, com testes.
- [ ] O `PLG-027` e o `PLG-028` rodam em toda plataforma do manifesto, com os testes de UI no simulador do iOS, no emulador do Android, no navegador, no Windows e no AWS Device Farm.
- [ ] A tabela de limites de `docs/ui/native-views.md` diz exatamente onde cada modo não funciona e por quê, e o `AGENTS.md` descreve as vistas nativas.
- [ ] Os portões de todo bloco, os sanitizers e a matriz completa do CI passaram, e o KB-459 tem todos os critérios conferidos.

#### Attachments

- None

### KB-506

- **Title:** Bloco 30 da GUI: GUIs em superfícies de saídas e de render targets
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 6
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-501](#kb-501), Bloco 7 do contrato de plugins

#### Description

Pertence ao [KB-431](#kb-431), em que o [KB-395](#kb-395) entrou, e fecha o [KB-395](#kb-395) com a parte de superfícies. O [KB-103](#kb-103), das GUIs no mundo, se apoia neste bloco. O bloco faz uma GUI montar numa superfície com o seu tamanho, escala, área segura e input: a tela, uma saída de outra tela, um render target que um quad no mundo mostra, ou outra janela do sistema nos desktops. Espera o bloco 7 do contrato de plugins, porque as superfícies são fontes de quadro do compositor.

Itens:

1. A `ui::Surface` com o seu tamanho, escala, área segura e input, e as GUIs montadas numa superfície.
2. As saídas de `platform::Outputs` viram superfícies, com o input das suas janelas nos desktops.
3. Superfícies de render target com injeção de ponteiro, e o `ui.surface(options)` no Lua com `surface:pointer(...)`, que mostram vistas `texture` e `stream` e os placeholders das vistas `layered`.
4. Nos desktops, uma GUI monta em outra janela do sistema operacional por uma saída.

Testes nos dois programas: o layout por superfície, o input injetado e o foco por superfície.

Demonstração: o teste `GUI-049` (GUI in a texture), ou o próximo código livre da categoria, mostra uma GUI desenhada num painel 3D e clicada por um raio, com o cartão de código.

Docs: `docs/ui/ui.md`, `docs/platform/displays.md` e `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano, mais as capturas das categorias de gráficos 3D e de telas.

#### Acceptance criteria

- [ ] As GUIs desenham na tela, numa saída, num render target e num quad no mundo, com input, em C++ e em Lua, com testes de layout, input injetado e foco por superfície.
- [ ] Nos desktops uma GUI monta em outra janela do sistema por uma saída, com teste.
- [ ] O teste `GUI-049` mostra uma GUI num painel 3D clicada por um raio, com o cartão de código.
- [ ] Os portões de todo bloco passaram, os docs descrevem as superfícies, e o KB-395 tem todos os critérios conferidos.

#### Attachments

- None

### KB-507

- **Title:** Bloco 31 da GUI: o editor de texto
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 7
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-488](#kb-488), [KB-494](#kb-494), [KB-499](#kb-499)

#### Description

Pertence ao [KB-432](#kb-432). O bloco cria o componente `textEditor`, um editor de texto para documentos grandes sobre o `text::Document`, com linhas virtualizadas, vários cursores, seleção retangular, busca e substituição, quebra suave e números de linha, e o estado guardado por documento. No tvOS a edição de textos longos não é um uso suportado, o que fica documentado.

Itens:

1. O tipo `textEditor` sobre a `ui::TextView`, com a janela de linhas sobre as `text::LineHeights`, só as linhas visíveis diagramadas, e a rolagem ancorada na primeira linha visível.
2. Vários cursores e seleções, com as teclas e o mouse de cada desktop e os comandos do menu no toque.
3. A seleção retangular.
4. Busca e substituição com maiúsculas, palavras inteiras e expressões regulares sobre o documento, na task pool para documentos grandes.
5. A quebra suave e a calha opcional de números de linha, as duas estilizadas como partes.
6. O estado do editor por documento, então um documento mostrado de novo volta como estava.

Testes: edição em escala, edições com vários cursores e desfazer, edições retangulares, IME, emoji e texto bidirecional, e um teste de alocação da rolagem de um documento grande. Benchmarks em `engine/bench` de abrir, rolar e digitar num arquivo de 100 000 linhas nos aparelhos do dono.

Demonstração: o teste `TXT-021` (Text editor), ou o próximo código livre da categoria, mostra um documento grande com vários cursores, seleção retangular, busca e substituição e a calha de linhas, com o cartão de código.

Docs: `docs/ui/text-editor.md`, listado em `docs/ui/README.md`, e `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`.

#### Acceptance criteria

- [ ] O `textEditor` existe em C++ e em Lua com vários cursores, seleção retangular, busca e substituição, quebra suave e números de linha, com testes de núcleo, de Lua e de UI, incluindo IME, emoji e texto bidirecional.
- [ ] Rolar um documento grande não aloca, conferido pelo `test::AllocationTracker`, e os benchmarks de 100 000 linhas estão medidos nos aparelhos do dono.
- [ ] O teste `TXT-021` mostra o editor de forma interativa com o cartão de código.
- [ ] Os portões de todo bloco e os sanitizers passaram, e o guia `docs/ui/text-editor.md` existe.

#### Attachments

- None

### KB-508

- **Title:** Bloco 32 da GUI: a vista do editor de código
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 7
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-507](#kb-507)

#### Description

Pertence ao [KB-432](#kb-432). O bloco cria o componente `codeEditor` sobre o `textEditor`, com a calha de números e marcadores, o realce pelo destacador genérico de regras, a dobra de regiões, o casamento de parênteses, o minimapa, as decorações e a comparação de dois documentos.

Itens:

1. O tipo `codeEditor` sobre o `textEditor`, com a calha de números e de marcadores.
2. O realce pelo `text::RuleHighlighter`, com regras que os apps nomeiam por arquivo e as cores dos tokens vindas dos tokens do tema.
3. A dobra por indentação e pelas regiões das regras.
4. O casamento de parênteses, a indentação automática e os pares que fecham sozinhos e são digitados por cima.
5. O minimapa.
6. As decorações para dicas embutidas e diagnósticos.
7. A comparação de dois documentos lado a lado e em linha.

Testes: cada recurso, e testes de alocação de uma edição que realça uma linha.

Demonstração: o teste `TXT-022` (Code editor), ou o próximo código livre da categoria, monta um editor de Lua com o destacador genérico, a dobra, o minimapa e a comparação, com o cartão de código, e recebe as sugestões do bloco 33.

Docs: `docs/ui/text-editor.md` e `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano.

#### Acceptance criteria

- [ ] O `codeEditor` existe em C++ e em Lua com realce, dobra, parênteses, minimapa, decorações e comparação, com testes de cada recurso.
- [ ] Uma edição que realça uma linha não aloca, conferido pelo `test::AllocationTracker`.
- [ ] O teste `TXT-022` monta um editor de Lua com o destacador genérico e a dobra, com o cartão de código.
- [ ] Os portões de todo bloco passaram, e os docs descrevem o editor de código.

#### Attachments

- None

### KB-509

- **Title:** Bloco 33 da GUI: os serviços de linguagem do editor de código
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 6
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-492](#kb-492), [KB-508](#kb-508)

#### Description

Pertence ao [KB-432](#kb-432). O bloco dá ao editor de código provedores assíncronos de linguagem, de que o núcleo não depende de nenhum: sugestões, dicas, ajuda de assinatura, ações de código, formatação e diagnósticos. Um provedor pode vir de um plugin, como um cliente de Language Server Protocol ou um parser. O Language Server Protocol precisa de um servidor, que nos desktops pode ser um processo e no iOS, no tvOS e na web, que não abrem processos, só um servidor remoto, o que fica documentado.

Itens:

1. O `ui::LanguageProvider` em C++ e em Lua, com ids de pedido, revisões e cancelamento.
2. As sugestões com a ordenação aproximada do desenho e as letras casadas, num overlay posto pelo `PopupPlacement`.
3. Dicas, ajuda de assinatura, ações de código e formatação.
4. Diagnósticos com marcadores, sublinhados e a lista.
5. Um provedor em Lua no projeto de testes que completa a API da Haylen a partir da referência, como exemplo da interface, mostrado no `TXT-022`.

Testes: respostas velhas descartadas, cancelamento e a ordenação.

Docs: a seção de provedores de `docs/ui/text-editor.md` e como um plugin traz um cliente de Language Server Protocol em cada plataforma.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`.

#### Acceptance criteria

- [ ] O `ui::LanguageProvider` existe em C++ e em Lua com sugestões, dicas, assinaturas, ações, formatação e diagnósticos, com testes de respostas velhas, cancelamento e ordenação.
- [ ] O `TXT-022` mostra as sugestões do provedor em Lua que completa a API da Haylen.
- [ ] Os docs explicam como um plugin traz um provedor e os limites do Language Server Protocol em cada plataforma.
- [ ] Os portões de todo bloco e os sanitizers passaram.

#### Attachments

- None

### KB-510

- **Title:** Bloco 34 da GUI: o editor de texto rico
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 6
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-507](#kb-507)

#### Description

Pertence ao [KB-432](#kb-432) e fecha o [KB-432](#kb-432). O bloco cria o componente `richTextEditor`, com estilos por trecho no mesmo modelo de documento, comandos para uma barra de ferramentas e a ida e volta da marcação do `text::RichTextDocument`.

Itens:

1. O tipo `richTextEditor` com os estilos dos trechos num `text::RangeSet`.
2. Comandos para uma barra de ferramentas: negrito, itálico, sublinhado, cor, fonte, tamanho, links e listas.
3. Importação e exportação da marcação do `text::RichTextDocument`.
4. As regras do texto nativo de todo campo, com o preenchimento automático desligado e o menu de edição do sistema.

Testes: estilos através de edições, desfazer e a ida e volta da marcação.

Demonstração: o teste `TXT-023` (Rich text editor), ou o próximo código livre da categoria, mostra um editor de texto rico com a barra de ferramentas, com o cartão de código.

Docs: `docs/ui/text-editor.md` e `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano, e a matriz completa do CI no fim deste bloco, que fecha o sexto grupo.

#### Acceptance criteria

- [ ] O `richTextEditor` existe em C++ e em Lua com estilos por trecho, comandos da barra e a marcação, com testes de estilos, desfazer e ida e volta.
- [ ] O teste `TXT-023` mostra o editor de texto rico de forma interativa com o cartão de código.
- [ ] Os portões de todo bloco e a matriz completa do CI passaram, e o KB-432 tem todos os critérios conferidos.

#### Attachments

- None

### KB-511

- **Title:** Bloco 35 da GUI: o inspetor e a paleta de comandos
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 6
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-483](#kb-483), [KB-498](#kb-498)

#### Description

Pertence ao [KB-437](#kb-437). O bloco cria o inspetor de propriedades ligado ao `core::TypeRegistry`, com editores por tipo que plugins ampliam e edições que se desfazem, e a paleta de comandos.

Itens:

1. Os `ui::PropertyEditors`, editores por tipo e por nome de propriedade que plugins ampliam, com editores para todo valor de estilo (pinturas, lados, cantos e sombras).
2. O tipo `inspector` sobre objetos do registro de tipos e tabelas de Lua com um schema, agrupado, com somente leitura e faixas.
3. Comandos que se desfazem, com junção, para as edições do inspetor.
4. O tipo `commandPalette` com ordenação aproximada, atalhos e comandos recentes.
5. O inspetor de depuração passa a usar o tipo `inspector`.

Testes nos dois programas: os editores por tipo, um editor de plugin, o desfazer com junção e a ordenação da paleta.

Demonstração: o teste `GUI-050` (Inspector and commands), ou o próximo código livre da categoria, mostra um inspetor que edita o estilo de um nó ao vivo e a paleta de comandos, com o cartão de código.

Docs: `docs/ui/tools.md`, listado em `docs/ui/README.md`, e `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano.

#### Acceptance criteria

- [ ] O `inspector` e a `commandPalette` existem em C++ e em Lua com testes de núcleo, Lua e UI, e um plugin acrescenta um editor de propriedade.
- [ ] As edições do inspetor se desfazem com junção, e o inspetor de depuração usa o tipo `inspector`.
- [ ] O teste `GUI-050` edita o estilo de um nó ao vivo, com o cartão de código.
- [ ] Os portões de todo bloco passaram, e o guia `docs/ui/tools.md` existe.

#### Attachments

- None

### KB-512

- **Title:** Bloco 36 da GUI: a grade de dados completa com a tabela em árvore e a linha do tempo
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 7
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-498](#kb-498)

#### Description

Pertence ao [KB-437](#kb-437). O bloco completa a grade de dados e a tabela em árvore que nasceram básicas no bloco 22 e cria a linha do tempo.

Itens:

1. O `dataGrid` completo: filtrar, redimensionar, reordenar e fixar colunas, células de vários tipos com edição no lugar, seleção de linhas e de células e navegação pelo teclado.
2. O `treeTable` completo, com filhos carregados sob demanda por uma fonte.
3. O tipo `timeline` com trilhas, clipes, chaves, zoom, deslocamento, cabeça de reprodução, encaixe e arrastes.

Testes: cada recurso, e testes de alocação da rolagem de uma grade de 100 000 linhas.

Demonstração: o teste `GUI-051` (Data grid and timeline), ou o próximo código livre da categoria, mostra uma grade grande com filtros e edição e uma linha do tempo com clipes e chaves, com o cartão de código.

Docs: `docs/ui/tools.md` e `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano.

#### Acceptance criteria

- [ ] O `dataGrid`, o `treeTable` e o `timeline` existem completos em C++ e em Lua, com testes de núcleo, Lua e UI.
- [ ] Rolar uma grade de 100 000 linhas não aloca, conferido pelo `test::AllocationTracker`.
- [ ] O teste `GUI-051` mostra a grade e a linha do tempo de forma interativa com o cartão de código.
- [ ] Os portões de todo bloco passaram, e os docs descrevem os componentes.

#### Attachments

- None

### KB-513

- **Title:** Bloco 37 da GUI: gráficos e seletores de data e hora
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 5
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-492](#kb-492), [KB-498](#kb-498)

#### Description

Pertence ao [KB-437](#kb-437). O bloco completa o gráfico interativo que nasceu básico no bloco 22 e cria os seletores de data e de hora, que seguem o locale do catálogo de localização.

Itens:

1. O `chart` completo, com áreas, dispersão e histogramas, eixos, legenda, valores no hover, zoom e deslocamento.
2. O `datePicker` e o `timePicker`, que seguem o locale do `localization::Catalog`, como campos com popovers.

Testes: cada tipo, e locales com outros primeiros dias da semana e outros calendários que o catálogo suporta.

Demonstração: o teste `GUI-052` (Charts and pickers), ou o próximo código livre da categoria, mostra gráficos com zoom e valores no hover e os seletores em vários locales, com o cartão de código.

Docs: `docs/ui/tools.md` e `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano.

#### Acceptance criteria

- [ ] O `chart` completo, o `datePicker` e o `timePicker` existem em C++ e em Lua, com testes de núcleo, Lua e UI.
- [ ] Os seletores seguem o primeiro dia da semana e o calendário do locale, com testes de vários locales.
- [ ] O teste `GUI-052` mostra os gráficos e os seletores de forma interativa com o cartão de código.
- [ ] Os portões de todo bloco passaram, e os docs descrevem os componentes.

#### Attachments

- None

### KB-514

- **Title:** Bloco 38 da GUI: vistas de mídia
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 7
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-500](#kb-500), [KB-506](#kb-506), [KB-511](#kb-511)

#### Description

Pertence ao [KB-437](#kb-437) e fecha o [KB-437](#kb-437). O bloco cria as vistas de mídia, que mostram com o próprio motor uma imagem, uma textura ou um render target, um som com a sua forma de onda, um vídeo e um modelo glTF com câmera orbital, e uma pré-visualização que escolhe a vista pelo tipo do asset, para pré-visualizar um arquivo ao tocar nele.

Itens:

1. O `imageView` com zoom, deslocamento, encaixe, o pixel sob o ponteiro e os canais.
2. O `soundView` com uma forma de onda feita na task pool, a cabeça de reprodução e tocar e pausar.
3. O `videoView` sobre o `Host::openVideo`, pelos quadros de GPU do bloco 24 onde o decodificador os entrega.
4. O `modelView`, um modelo glTF desenhado pelo renderizador 3D num render target com câmera orbital, luzes e animações.
5. O `filePreview`, que escolhe a vista pelo tipo do asset.

Testes nos dois programas: cada vista, e a escolha do `filePreview` por tipo de asset.

Demonstração: o teste `GUI-053` (Media previews), ou o próximo código livre da categoria, mostra uma lista de arquivos cujo toque abre a pré-visualização de uma imagem, um som, um vídeo e um modelo glTF, com o cartão de código.

Docs: `docs/ui/tools.md` e `docs/lua-api/ui.md`.

Portões: os de todo bloco do plano, mais `haylen test --sanitizers address` e `--sanitizers thread`, e as capturas das categorias de vídeo e de gráficos 3D.

#### Acceptance criteria

- [ ] O `imageView`, o `soundView`, o `videoView`, o `modelView` e o `filePreview` existem em C++ e em Lua, com testes de núcleo, Lua e UI.
- [ ] As vistas de mídia mostram imagem, som, vídeo e glTF em todas as plataformas.
- [ ] O teste `GUI-053` mostra a pré-visualização de cada tipo de arquivo de forma interativa com o cartão de código.
- [ ] Os portões de todo bloco e os sanitizers passaram, e o KB-437 tem todos os critérios conferidos, inclusive os controles de toque na GUI própria desde o bloco 13.

#### Attachments

- None

### KB-515

- **Title:** Bloco 39 da GUI: as ferramentas de inspeção da GUI
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 6
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-501](#kb-501), [KB-511](#kb-511)

#### Description

Pertence ao [KB-431](#kb-431), cuja descrição pede as ferramentas de inspeção e depuração visual da árvore, do layout, do recorte, do foco e dos eventos, e fecha a parte de GUI do [KB-438](#kb-438), que fica aberto pela parte dos runtimes incorporados. O bloco dá ao desenvolvimento a árvore das GUIs montadas, as bordas de layout, o estilo resolvido com a origem de cada valor, o caminho do foco, o log de eventos e os contadores, em toda plataforma.

Itens:

1. A árvore das GUIs montadas com tipo, id, retângulo, recorte, restrições, foco e estado.
2. O overlay de limites de layout, margens, preenchimentos e recortes.
3. O inspetor de estilo: o estilo resolvido de um nó e de cada parte com a camada que deu cada valor (tipo, estilo do componente, variante, classe, estilo do nó, bloco de estado e transição em andamento), e as vistas nativas com o seu modo, quadro, recorte e faixas.
4. O caminho do foco e os alvos que a busca de foco vê, o log de eventos dos últimos quadros e os contadores de layout, de estilo e de pintura.
5. As ferramentas se abrem pelo terminal de `haylen app run` e pela sessão de desenvolvimento, em toda plataforma.
6. Um hot reload mantém o foco, a rolagem, a seleção e as vistas nativas, com testes.

Testes: a árvore e o inspetor de estilo com as origens de cada valor, o log de eventos, e o hot reload que mantém o foco, a rolagem, a seleção e as vistas nativas.

Docs: `docs/tools/developer-tools.md` e `docs/reference/commands.md`.

Portões: os de todo bloco do plano.

#### Acceptance criteria

- [ ] A árvore das GUIs, as bordas de layout, o inspetor de estilo com a origem de cada valor, o caminho do foco, o log de eventos e os contadores abrem pelo terminal de `haylen app run` em toda plataforma, com testes.
- [ ] Um hot reload mantém o foco, a rolagem, a seleção e as vistas nativas, com testes.
- [ ] Os portões de todo bloco passaram, os docs e a referência de comandos descrevem as ferramentas, e o KB-438 registra que a sua parte de GUI terminou.

#### Attachments

- None

### KB-516

- **Title:** Bloco 40 da GUI: componentes em Lua e as medidas finais
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 6
- **Parent:** [KB-431](#kb-431)
- **Dependencies:** [KB-505](#kb-505), [KB-510](#kb-510), [KB-514](#kb-514), [KB-515](#kb-515)

#### Description

Pertence ao [KB-431](#kb-431), cuja descrição pede componentes reutilizáveis, data binding opcional e componentes com desenho próprio em Lua, e fecha o plano da GUI com as medidas de desempenho contra os números de antes do bloco 1.

Itens:

1. O `ui.define(kind, build)` para componentes reutilizáveis em Lua, cujo tipo recebe propriedades de estilo, partes e variantes como um tipo embutido.
2. O `ui.model(table)` e o `bind` para data binding opcional.
3. Callbacks `paint` dos nós em Lua, que rodam só quando a pintura está suja.
4. As medidas dos benchmarks de UI de `engine/bench` (uma tela de configurações, uma lista longa, o editor de código e uma lista de vistas nativas), dos bytes de um nó simples e de um estilo resolvido, e do tempo até o primeiro quadro completo de uma tela de configurações, no iPhone, na Apple TV e no notebook Windows do dono e num celular Android modesto, contra os números de antes do bloco 1, com o que ficou mais lento corrigido e os números escritos em `docs/ui/ui.md`.
5. Uma passada final em `docs/ui/` e em `docs/lua-api/ui.md`, para todo tipo, propriedade, parte, estado e opção ter o seu exemplo.

Testes em `engine/lua/tests/ui/`: um componente definido em Lua com estilo, partes e variantes, o data binding nos dois sentidos e um `paint` que só roda com a pintura suja.

Demonstração: o teste `GUI-054` (Components in Lua), ou o próximo código livre da categoria, mostra componentes definidos em Lua com variantes, um formulário ligado a um modelo e um nó com desenho próprio, com o cartão de código.

Portões: os de todo bloco do plano, e a matriz completa do CI no fim deste bloco, que fecha o sétimo grupo e a linha.

#### Acceptance criteria

- [ ] O `ui.define`, o `ui.model` com `bind` e os callbacks `paint` existem em Lua, com testes.
- [ ] Os benchmarks de UI, os bytes de um nó e de um estilo resolvido e o tempo até o primeiro quadro completo estão medidos nos aparelhos do dono contra os números de antes do bloco 1, nada ficou mais lento e os números estão em `docs/ui/ui.md`.
- [ ] Todo tipo, propriedade, parte, estado e opção da GUI tem exemplo em `docs/ui/` e em `docs/lua-api/ui.md`.
- [ ] O teste `GUI-054` mostra componentes em Lua de forma interativa com o cartão de código, e os portões de todo bloco e a matriz completa do CI passaram.

#### Attachments

- None

<!-- KANBAN:CARDS:END -->

## Working agreements

### Scope and flow

- **Scope:** o trabalho que falta na Haylen. Haylen é uma engine reutilizável para jogos, aplicações multimídia e apps. Ela é 2D e organizada para o 3D crescer ao lado, com núcleo em C++20 distribuído como biblioteca CMake. Lua é a linguagem principal dos apps, pelo Varn, e toda a API continua disponível em C++. O runtime executa um pacote de app (pasta ou `.zip`) com `haylen.json`, os módulos Lua em `source/` (com `source/main.lua` como ponto de entrada) e os recursos em `content/`. A engine é compilada uma vez nos SDKs de cada alvo, e um app Lua é só o pacote, que o comando `haylen` leva ao projeto nativo que gera a cada build a partir dos templates do backend da plataforma. Apps C++ compilam só o próprio código contra o mesmo SDK, com `haylen_add_app`. Plataformas: macOS, Windows, Linux, iOS e iPadOS, Mac Catalyst, tvOS, visionOS, Android (celular, tablet e Android TV num só APK) e web desktop e mobile (WebGPU, com WebGL2 como alternativa onde o WebGPU não começa). watchOS não é possível. Todo tipo de app de desktop: janelas comuns, sem moldura, transparentes, sempre no topo e com cliques atravessando, para apps que vivem na área de trabalho ou em cima da barra de tarefas. Runtime web pronto para um editor web (em outro repositório), com pacotes entregues em tempo de execução, reinício sem recarregar a página, hot reload e erros com a pilha do Lua enviados ao JavaScript. Samples em `samples/<categoria>/`, com o jogo Tiny Island, de arte própria, e o projeto de testes com um teste de cada recurso da engine. Resolução de design configurável com a UI sempre dentro da safe area. Alta performance (milhões de sprites), processamento assíncrono e código de produto, sem gambiarras.
- **Pedidos do dono:** todo pedido do dono vira um cartão antes do trabalho começar, e o cartão é atualizado a cada avanço substancial do trabalho.
- **Quem escreve o quadro:** o coordenador é o único que edita este arquivo. Os streams reportam o que terminaram, com commit, testes e documentação, e o coordenador move o cartão.
- **Start boundary:** a primeira entrada real em doing.
- **Finish boundary:** done só com o resultado implementado, exportado para Lua quando é API, testado e documentado, com a evidência registrada no cartão.
- **Active WIP limit:** não definido, porque vários streams trabalham em paralelo.
- **WIP membership:** cartões começados e não terminados em doing, review e testing, mais os cartões bloqueados que já começaram. Cartões arquivados nunca contam.
- **Service expectation:** não definida. Não há previsão medida.
- **Time convention:** America/Sao_Paulo.
- **Idioma:** o texto dos cartões é em português, para o dono, e os marcadores, as chaves dos campos e os valores de status, tipo e prioridade ficam em inglês.
- **Version control:** versionado a pedido do dono. O `KANBAN.md` faz parte do repositório, como o `AGENTS.md` diz, porque os streams leem os cartões nas suas worktrees e os testes do repositório conferem o quadro.
- **Passado:** nenhum cartão registra como algo era antes. Cada cartão descreve o que falta e, quando termina, o que existe.
- **Updates:** o coordenador atualiza o cartão e a célula dele logo depois de cada mudança do trabalho (começo, passo substancial, bloqueio, revisão ou teste, fim, retirada), antes de relatar e antes da próxima tarefa, sem juntar mudanças para depois.
- **Sensitive data:** o quadro nunca guarda credenciais, chaves, tokens, senhas, endereços IP, nomes de máquinas pessoais, URLs assinadas, e-mails, IDs de conta ou caminhos absolutos privados. Uma coisa sensível é nomeada pelo papel ou pelo nome da variável.

### Board rules

- **Layout:** The title `# Project Kanban` and the board open the file. Active card records follow in numeric ID order, then these agreements, then the archive as the last section.
- **Next ID:** KB-517. A new card takes the larger of the highest retained ID plus one and this value. Advance it with every new card and never reuse or renumber an ID, even after the archive is cleared.
- **Records:** Card records are the source of truth. Update the board and records together through direct Markdown edits.
- **Cells:** One card per cell with its linked ID and title, priority, type and complexity. Unused cells hold `—`.
- **Column counts:** Each column header shows its number of cards on the board, such as `TODO (3 tasks)`, `TODO (1 task)` or `TODO (0 tasks)`. DONE also shows the window, such as `DONE (12 tasks, 30 days)`, or only the count with `Done window: all`. Archived cards are not counted. Every edit that changes a column updates its count in the same edit.
- **Card links:** Each card heading is `### KB-nnn` alone, followed by its `Title` field. Links use the lowercase ID, such as `#kb-001`, so a title change breaks no link. No HTML anchors.
- **Terms:** Types use common work-item words such as feature, bug, fix or hotfix. Common status and priority words map to the six statuses and four priorities. Canceled or duplicate work is a withdrawal, not done. A word never blocks an edit.
- **Progress:** Started work may carry a `Progress` field with its current state in one or two sentences, rewritten at each substantial step and never appended.
- **Column order:** TODO, DOING, BLOCKED, REVIEW and TESTING put the highest priority on top: critical → high → medium → low, then numeric ID ascending.
- **DONE order:** Most recently finished on top: Finished date descending, then numeric ID descending. `unknown` dates go at the bottom.
- **Unblock:** A blocked card returns to the column in its Blocked from field, and its blocked fields are removed.
- **Moves:** Only the affected columns change, with their header counts, plus done-window archiving. Cells below a departing card move up one row, and cells below an inserted card move down one row.
- **Done window:** 30 calendar days, shown in the DONE header. A card finished on 2026-10-25 stays through 2026-11-24. The first edit on or after 2026-11-25 archives it. Check the window on every edit. An older done card gets `Archived` with the date, loses its cell and moves to the end of the archive. A shorter window archives more cards at once. A longer one does not restore archived cards.
- **Finished:** Required on every done card, with the actual completion date or `unknown`. A completion reported or observed today uses today's date, unless the person gives an earlier actual date. Unknown dates keep the card on the board, at the bottom of DONE.
- **Priority change:** Move the cell to its new priority position within its column. A done card keeps its place.
- **Reopen:** Remove Finished and any Archived field, move an archived record back to Cards, record why and place the cell by its new column's rule.
- **Priority labels:** 🔴 critical, 🟠 high, 🟡 medium, 🟢 low.
- **Archive:** Archived records live only below `## Archive`, each added at the end when archived. Deleting everything below that heading clears old work, and the next edit restores the marker. Delete archived records only on request.
- **Withdrawal:** A canceled, duplicate or replaced card keeps its last status, gets Archived with the date, a `Closed as` value and the reason, and moves to the archive.
- **Restore:** Only on request. Remove Archived, and `Closed as` for a withdrawn card, move the record back to Cards in ID order and place the cell by its column's rule. A done card still outside the window stays archived.

## Archive

<!-- KANBAN:ARCHIVE -->

### KB-002

- **Title:** Plugin de exemplo do Tiny Island só com APIs da plataforma
- **Status:** todo
- **Type:** feature
- **Priority:** low
- **Complexity:** 5
- **Closed as:** canceled
- **Archived:** 2026-11-24
- **Parent:** [KB-001 · Arte, samples e jogos](#kb-001)

#### Description

Cancelado: o plugin sai do sample pelo [KB-303](#kb-303), porque plugins não ficam neste repositório.

**Plugin de exemplo do Tiny Island** só com APIs da plataforma. Existe: o plugin local `sign-in` do sample entra pelo Credential Manager no Android (`SignInPlugin`, com o client id do parâmetro `clientId`) e pelo script de um serviço de identidade na web, e nas outras plataformas tem só a API Lua, com `available` falso. Falta: refazê-lo só com APIs da plataforma, porque os plugins de SDKs de terceiros não ficam neste repositório e o módulo Android usa a biblioteca de identidade de terceiros enquanto a web carrega o script desse serviço. Um caminho é o Credential Manager com senha ou passkey no Android, o AuthenticationServices na Apple e a Credential Management API na web, com um teste de UI do login.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-265

- **Title:** O Tiny Island não compila para iOS, tvOS e macOS porque o plugin sign-in do repositório irmão de plugins só…
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 3
- **Closed as:** canceled
- **Archived:** 2026-11-24
- **Parent:** [KB-031 · Suporte 3D e XR](#kb-031)

#### Description

Cancelado: o plugin sai do sample pelo [KB-303](#kb-303), porque plugins não ficam neste repositório.

Etapa: Revisão.

O Tiny Island não compila para iOS, tvOS e macOS porque o plugin `sign-in` do repositório irmão de plugins só tem Android e web. Todo sample roda em todas as plataformas: o plugin ganha a parte Apple (Sign in with Apple e o Game Center onde couber), com o seu sample e teste, e o Tiny Island compila e roda nos simuladores da Apple.

A complexidade é uma estimativa provisória pelo tamanho do item.

#### Acceptance criteria

- [ ] O que a descrição pede está implementado, exportado para Lua quando é API, testado e documentado, sem nada silenciado nem mascarado.

#### Attachments

- None

### KB-297

- **Title:** Medir o custo do JSON nos carregamentos
- **Status:** todo
- **Type:** spike
- **Priority:** low
- **Complexity:** 3
- **Closed as:** canceled
- **Archived:** 2026-11-24

#### Description

Pergunta: quanto do tempo de carga de mapas do Tiled, esqueletos, atlas, localização e `haylen.json` vai na leitura do JSON pelo nlohmann/json, nos aparelhos modestos? Duração: um dia. Resultado: uma tabela em `docs/graphics/rendering.md` ou no guia de assets com o tempo de cada formato, e, se o JSON pesar, as opções para o dono com o que as engines de referência fazem. O nlohmann/json é parte da base fixa do contrato de plugins, então qualquer troca vai ao dono antes.

A complexidade é uma estimativa provisória.

Motivo da retirada: o dono decidiu que o JSON da engine continua sendo o nlohmann/json, então medir o custo para avaliar uma troca não tem uso.

#### Acceptance criteria

- [ ] A tabela com o tempo de leitura do JSON de cada formato em pelo menos um aparelho modesto.
- [ ] Uma recomendação ao dono, se o JSON pesar.

#### Attachments

- None
