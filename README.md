# OBS Scene Groups Manager

**Versão:** 1.0.0  
**Plataforma:** Plugin nativo em C++17 / Qt 5.15.2 / CMake para **OBS Studio 27.2.4** (Windows 10/11).

O **OBS Scene Groups Manager** adiciona um dock nativo (`SCENE GROUPS MANAGER`) dentro do próprio OBS Studio para organizar cenas existentes em grupos, controlar a visibilidade na Múltipla Tela nativa (`show_in_multiview`), consumir automaticamente cenas após saírem efetivamente do Programa e restaurá-las manualmente em um novo ciclo.

## Recursos principais

- Dock nativo acoplável, flutuante e redimensionável via `obs_frontend_add_dock` (API do OBS 27.2.4).
- CRUD completo de grupos (criar, renomear, excluir sem remover cenas do OBS, expandir/recolher).
- Associação múltipla de cenas (seleção/remoção em lote, pesquisa instantânea).
- Regra N:N: uma cena permanece disponível enquanto **pelo menos um** grupo ao qual pertence estiver ativo (exceto se já tiver sido consumida).
- Rastreamento de **Programa vs. Preview** compatível com Studio Mode ativado ou desativado.
- Consumo automático **somente** após confirmação de saída efetiva do Programa (nunca em Preview, seleção, inicialização, troca de coleção, transição abortada ou encerramento).
- Proteção absoluta da cena atualmente no Programa.
- Botão independente **RESTAURAR CENAS UTILIZADAS** com confirmação (sem afetar Programa/Preview).
- Persistência local JSON atômica com backup (`.bak`), preservação de arquivo corrompido (`.corrupt.*`) e isolamento por coleção de cenas.
- Identificadores estáveis de cena via private settings (`osgm_scene_id`), já que `obs_source_get_uuid()` não existe no OBS 27.2.4.

## Limitação documentada do OBS 27.2.4

A API pública `obs-frontend-api.h` do OBS 27.2.4 não expõe uma função oficial para forçar `OBSProjector::UpdateMultiview()` a reconstruir uma janela Multiview já aberta. O plugin grava `show_in_multiview` imediatamente, faz uma tentativa segura não invasiva via Qt MetaObject (sem patch binário nem acesso a structs privados) e sinaliza no dock caso a janela aberta precise ser atualizada/reaberta. Consulte [`docs/API-COMPATIBILITY.md`](docs/API-COMPATIBILITY.md).

## Estrutura do repositório

- `src/` — núcleo C++17, adaptador OBS 27.2.4, dock Qt 5.15.2 e persistência JSON atômica.
- `tests/` — suíte automatizada C++17 cobrindo os 25 cenários obrigatórios (23 funções de teste executadas com `0` falhas).
- `scripts/` — scripts PowerShell para compilar, empacotar, instalar e remover no Windows.
- `data/locale/` — traduções `pt-BR.ini` e `en-US.ini`.
- `docs/` — [`ARCHITECTURE.md`](docs/ARCHITECTURE.md), [`API-COMPATIBILITY.md`](docs/API-COMPATIBILITY.md), [`INSTALLATION.md`](docs/INSTALLATION.md) e [`TEST-REPORT.md`](docs/TEST-REPORT.md).

## Compilação rápida (Windows)

Consulte [`docs/INSTALLATION.md`](docs/INSTALLATION.md) para os comandos completos com Visual Studio 2019, Qt 5.15.2 e código-fonte do OBS Studio 27.2.4.
