// Wild Riders Arcade 4K: Brazilian Portuguese, looked up from the English text
#include "wildhope.h"
#include "wh_config.h"
#include <cstring>
#include <string_view>
#include <unordered_map>

namespace wildhope
{
static const std::unordered_map<std::string_view, const char *> pt {
	// picture
	{ "PICTURE", "IMAGEM" }, { "GAME & SOUND", "JOGO E SOM" }, { "CONTROLS", "CONTROLES" }, { "CHEATS", "TRAPAÇAS" },
	{ "ON", "SIM" }, { "OFF", "NÃO" },
	{ "Game resolution", "Resolução do jogo" }, { "SCREEN", "TELA" },
	{ "The 3D is really drawn at this size: nothing is stretched, everything stays sharp up to 4K. \"Screen\" follows your monitor.",
		"O 3D é realmente desenhado neste tamanho: nada é esticado, tudo fica nítido até em 4K. \"Tela\" segue o seu monitor." },
	{ "Larger than your monitor: finer edges, but much heavier for the graphics card.",
		"Maior que o seu monitor: contornos mais finos, mas bem mais pesado para a placa de vídeo." },
	{ "Aspect ratio", "Formato" }, { "4/3 ORIGINAL", "4/3 ORIGINAL" }, { "ULTRA-WIDE", "ULTRAWIDE" },
	{ "16/9 and ultra-wide show more scenery on both sides, without stretching. Ultra-wide fills the whole window.",
		"16/9 e ultrawide mostram mais cenário dos dois lados, sem esticar a imagem. Ultrawide preenche a janela inteira." },
	{ "Textures", "Texturas" }, { "ORIGINAL", "ORIGINAL" },
	{ "Redraws the game textures (logos, jackets, buildings, counters) with finer lines. ×4 is ideal in 4K.",
		"Redesenha as texturas do jogo (logotipos, jaquetas, prédios, contadores) com traços mais finos. ×4 é o ideal em 4K." },
	{ "Road sharpness", "Nitidez da pista" },
	{ "Keeps the asphalt and the markings sharp all the way down the road.", "Mantém o asfalto e as faixas nítidos até o fim da rua." },
	{ "Window", "Janela" }, { "FULL SCREEN", "TELA CHEIA" },
	{ "Only the sizes your monitor can show are listed. F11 or Alt+Enter also switches during the game.",
		"Só aparecem os tamanhos que o seu monitor suporta. F11 ou Alt+Enter também alternam durante o jogo." },
	{ "Vertical sync", "Sincronização vertical" },
	{ "Avoids torn images, and locks the game to your monitor for a steady ride. Best left on.",
		"Evita imagens cortadas e sincroniza o jogo com o monitor para ficar fluido. Melhor deixar ligada." },
	{ "Transparency", "Transparências" }, { "PERFECT", "PERFEITAS" }, { "FAST", "RÁPIDAS" },
	{ "\"Perfect\" sorts every pixel: for a good graphics card.", "\"Perfeitas\" ordena cada pixel: para uma boa placa de vídeo." },
	{ "Graphics engine", "Motor gráfico" },
	{ "Only change this if the picture misbehaves on your PC.", "Só mude se a imagem der problema no seu PC." },
	{ "Frame counter", "Contador de quadros" },
	{ "Shows the frames per second and the real size of the picture.", "Mostra os quadros por segundo e o tamanho real da imagem." },
	// game
	{ "Volume", "Volume" }, { "Music, engines and sirens.", "Música, motores e sirenes." },
	{ "Game version", "Versão do jogo" }, { "JAPAN", "JAPÃO" }, { "USA", "EUA" }, { "EXPORT", "EXPORTAÇÃO" },
	{ "Export: English, metres and km/h. USA: English, feet and mph. Japan: Japanese, metres and km/h.",
		"Exportação: inglês, metros e km/h. EUA: inglês, pés e mph. Japão: japonês, metros e km/h." },
	{ "Difficulty", "Dificuldade" }, { "VERY EASY", "MUITO FÁCIL" }, { "EASY", "FÁCIL" }, { "NORMAL", "NORMAL" }, { "HARD", "DIFÍCIL" }, { "VERY HARD", "MUITO DIFÍCIL" },
	{ "The real hidden setting of the arcade machine.", "O verdadeiro ajuste escondido do fliperama." },
	{ "Skip the instructions", "Pular as instruções" },
	{ "Removes the help balloons, like the brake pedal + Start on the machine.", "Remove os balões de ajuda, como o pedal de freio + Start no fliperama." },
	{ "Keyboard steering", "Guidão no teclado" }, { "SOFT", "SUAVE" },
	{ "How fast the handlebar turns with the arrow keys.", "A velocidade com que o guidão vira com as setas." },
	{ "Rewind", "Rebobinar" }, { "SHORT", "CURTO" }, { "MEDIUM", "MÉDIO" }, { "LONG", "LONGO" },
	{ "Keeps the game in memory to go back in time. Short 384 MB, medium 768 MB, long 2 GB of memory.",
		"Guarda o jogo na memória para voltar no tempo. Curto 384 MB, médio 768 MB, longo 2 GB de memória." },
	{ "Fast forward", "Avanço rápido" }, { "The speed while the key is held.", "A velocidade enquanto a tecla está pressionada." },
	{ "Processor", "Processador" }, { "MULTI-CORE", "MULTI-NÚCLEO" }, { "SINGLE", "SIMPLES" },
	{ "Multi-core: the smoothest. Only change it if something is wrong.", "Multi-núcleo: o mais fluido. Só mude se houver algum problema." },
	{ " (Next time the game starts.)", " (Na próxima vez que o jogo iniciar.)" },
	// cheats
	{ "Outrun the police", "Despistar a polícia" },
	{ "The police car can't catch you any more: the distance stays at its maximum.", "A viatura não consegue mais te alcançar: a distância fica sempre no máximo." },
	{ "Wild points", "Pontos Wild" }, { "Multiplies every point you earn.", "Multiplica todos os pontos que você ganha." },
	{ "Start at", "Começar em" },
	{ "Starts right in the chosen section. Set it before you choose your rider.", "Começa direto na seção escolhida. Ajuste antes de escolher o piloto." },
	{ "No cops around here.", "Aqui não tem polícia." },
	{ "Cheats also work during the ride, from the pause menu.", "As trapaças também funcionam durante a corrida, pelo menu de pausa." },
	{ "Normal start", "Início normal" }, { "2 · The cliff", "2 · O penhasco" }, { "3 · The pool", "3 · A piscina" }, { "4 · The villa", "4 · A mansão" },
	{ "5 · The bridge", "5 · A ponte" }, { "6 · The tank truck", "6 · O caminhão-tanque" }, { "7 · The crossroads", "7 · O cruzamento" },
	{ "8 · The hotel", "8 · O hotel" }, { "9 · The park", "9 · O parque" }, { "10 · The highway", "10 · A rodovia" }, { "11 · The building site", "11 · A obra" },
	{ "12 · The police station", "12 · A delegacia" }, { "13 · The station", "13 · A estação" }, { "14 · The bank", "14 · O banco" },
	{ "15 · The back alleys", "15 · Os becos" }, { "16 · The bayside", "16 · A orla" }, { "17 · The harbour", "17 · O porto" },
	{ "18 · The last stretch", "18 · A reta final" }, { "Ending credits", "Créditos finais" },
	// controls
	{ "Accelerate", "Acelerar" }, { "Brake", "Frear" }, { "Rear brake: drift", "Freio traseiro: derrapar" }, { "Turn left", "Guidão à esquerda" },
	{ "Turn right", "Guidão à direita" }, { "Pull: jump", "Puxar: pular" }, { "Push: slide", "Empurrar: deslizar" }, { "Start", "Start" },
	{ "Save", "Salvar" }, { "Load", "Carregar" }, { "Pause menu", "Menu de pausa" },
	{ "Pad (not connected)", "Controle (desconectado)" }, { "KEYBOARD", "TECLADO" },
	{ "Enter or click, then press the new key. Esc cancels.", "Enter ou clique, depois pressione a nova tecla. Esc cancela." },
	{ "Enter or click, then press the pad button.", "Enter ou clique, depois pressione o botão do controle." },
	{ "PRESS!", "APERTE!" }, { "Restore the defaults", "Restaurar o padrão" }, { "Puts the first keys and buttons back.", "Volta às teclas e aos botões originais." },
	{ "Page Up / Page Down (or LB / RB) changes the page.", "Page Up / Page Down (ou LB / RB) muda de página." },
	// launcher
	{ "Everything is ready. Hit the gas!", "Tudo pronto. Pé na tábua!" },
	{ "Choose your wldrider.zip file, or drop it on this window. No other file is needed.",
		"Escolha o seu arquivo wldrider.zip ou solte-o nesta janela. Nenhum outro arquivo é necessário." },
	{ "RIDE!", "ACELERAR!" }, { "ADD", "ADICIONAR" }, { "MY ROM", "MINHA ROM" },
	{ "QUIT", "SAIR" }, { "See you on the road.", "A gente se vê na estrada." },
	{ "CHANGE ROM", "TROCAR ROM" }, { "Replaces the game file.", "Substitui o arquivo do jogo." },
	{ "Shows the launcher in French.", "Mostra o menu em francês." }, { "Shows the launcher in English.", "Mostra o menu em inglês." },
	{ "Shows the launcher in Brazilian Portuguese.", "Mostra o menu em português do Brasil." },
	{ "START YOUR ENGINE!", "LIGUE O MOTOR!" },
	{ "This file is not a readable .zip or .7z archive.", "Este arquivo não é um .zip ou .7z legível." },
	{ "This is not Wild Riders: the wldrider.zip archive is needed.", "Isto não é Wild Riders: é preciso o arquivo wldrider.zip." },
	{ "Incomplete archive: ", "Arquivo incompleto: " }, { " files recognized.", " arquivos reconhecidos." },
	{ "Copy failed: disk full or protected folder?", "Falha ao copiar: disco cheio ou pasta protegida?" },
	{ "Choose your wldrider.zip file", "Escolha o seu arquivo wldrider.zip" },
	// pause
	{ "PAUSE", "PAUSA" }, { "RESUME", "CONTINUAR" }, { "Back exactly where you stopped.", "Volta exatamente onde você parou." },
	{ "SAVE", "SALVAR" }, { "Saves the game right here. Also with F8.", "Salva o jogo neste ponto. Também com F8." }, { "Game saved", "Jogo salvo" },
	{ "LOAD", "CARREGAR" }, { "Back to the saved game. Also with F9.", "Volta ao jogo salvo. Também com F9." }, { "No saved game yet.", "Nenhum jogo salvo ainda." }, { "Game loaded", "Jogo carregado" },
	{ "RESTART", "RECOMEÇAR" }, { "Restarts the game from the beginning.", "Reinicia o jogo desde o começo." },
	{ "LAUNCHER", "MENU INICIAL" }, { "Leaves the game, back to the launcher.", "Sai do jogo e volta ao menu inicial." },
	{ "REWIND", "VOLTAR" }, { "FORWARD", "AVANÇAR" },
	// updates
	{ "Check for updates", "Procurar atualizações" },
	{ "When the launcher opens, asks GitHub if there is a newer version. Nothing is installed unless you say so.", "Ao abrir o menu, pergunta ao GitHub se existe uma versão mais nova. Nada é instalado sem você pedir." },
	{ "DOWNLOADING", "BAIXANDO" },
	{ "UPDATE NOW", "ATUALIZAR AGORA" },
	{ "The program restarts by itself at the end. You can play meanwhile: your game won't be interrupted.", "O programa reinicia sozinho no final. Você pode jogar enquanto isso: a partida não será interrompida." },
	{ "Downloads and installs the new version, then restarts. Your ROM, save and settings are kept.", "Baixa e instala a nova versão e depois reinicia. Sua ROM, seu jogo salvo e suas opções são mantidos." },
	{ "Looks for a new version on GitHub now.", "Procura agora uma nova versão no GitHub." },
	{ "Update done: version ", "Atualização concluída: versão " },
	{ ". Your ROM, save and settings are still here.", ". Sua ROM, seu jogo salvo e suas opções continuam aqui." },
	{ "You have the latest version: ", "Você já tem a versão mais recente: " },
	{ "GitHub can't be reached. Check your connection and try again.", "Não foi possível acessar o GitHub. Verifique sua conexão e tente de novo." },
	{ "GitHub's answer can't be read. Try again later.", "Resposta do GitHub ilegível. Tente mais tarde." },
	{ "The download was interrupted. Nothing was changed: you can try again.", "O download foi interrompido. Nada mudou: você pode tentar de novo." },
	{ "The downloaded file is damaged. Nothing was changed: you can try again.", "O arquivo baixado está corrompido. Nada mudou: você pode tentar de novo." },
	{ "Can't write the file: disk full or protected folder? Nothing was changed.", "Não foi possível gravar o arquivo: disco cheio ou pasta protegida? Nada mudou." },
	{ "The published file is not newer than yours. Nothing was changed.", "O arquivo publicado não é mais novo que o seu. Nada mudou." },
	{ "Protected folder: move the game's folder, to the Desktop for example, and try again. Nothing was changed.", "Pasta protegida: mova a pasta do jogo, por exemplo para a Área de Trabalho, e tente de novo. Nada mudou." },
	{ "Graphics problem: changed to ", "Problema gráfico: mudou para " },
};

const char *tr(const char *f, const char *e)
{
	if (opt.language == 0)
		return f;
	if (opt.language == 2)
	{
		const auto it = pt.find(e);
		if (it != pt.end())
			return it->second;
#ifdef WH_TEST
		printf("PT manquant: %s\n", e);
#endif
	}
	return e;
}
}
