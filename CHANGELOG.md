# Changelog

## [1.0.0] - 2026-12-27

### Adicionado
- Implementação inicial do plugin nativo **OBS Scene Groups Manager** para OBS Studio 27.2.4 (C++17, Qt 5.15.2, CMake).
- Dock nativo `SCENE GROUPS MANAGER` registrado com `obs_frontend_add_dock`.
- Gerenciamento de grupos com suporte a cenas em múltiplos grupos (N:N) e pesquisa.
- Controle da propriedade nativa `show_in_multiview` com proteção absoluta da cena atual no Programa.
- Máquina de estados `SceneTracker` diferenciando Programa e Preview (Studio Mode ON/OFF) com tratamento de transições interrompidas/revertidas.
- Identificadores estáveis de cena via private settings (`osgm_scene_id`) compatíveis com OBS 27.2.4.
- Persistência JSON atômica com backup `.bak`, preservação de arquivos inválidos `.corrupt.*` e isolamento por coleção de cenas.
- Restauração manual independente com confirmação.
- Suíte de testes unitários C++17 cobrindo os 25 cenários obrigatórios.
- Scripts PowerShell de build, empacotamento, instalação e remoção no Windows.
- Documentação técnica: `API-COMPATIBILITY.md`, `ARCHITECTURE.md`, `INSTALLATION.md` e `TEST-REPORT.md`.
