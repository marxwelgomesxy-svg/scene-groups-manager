# Arquitetura — OBS Scene Groups Manager

## 1. Visão Geral

O plugin foi projetado com separação estrita entre **lógica de domínio C++17 pura** (independente de Qt e de libobs em tempo de teste), **camada de integração OBS Studio 27.2.4** e **camada de interface Qt 5.15.2**.

```
┌──────────────────────────────────────────────────────────┐
│                 SceneGroupsDock (Qt 5.15)                │
│  Dock nativo via obs_frontend_add_dock (OBS 27.2.4)      │
└────────────────────────────┬─────────────────────────────┘
                             │ sinais / ações na UI thread
┌────────────────────────────▼─────────────────────────────┐
│                   PluginController                       │
│  (plugin-main.cpp) — lifecycle, eventos e thread safety  │
└──┬────────────────────┬───────────────────┬──────────────┘
   │                    │                   │
┌──▼──────────────┐ ┌───▼──────────────┐ ┌──▼──────────────┐
│SceneGroupsMgr   │ │  SceneTracker    │ │PersistenceStore │
│grupos, N:N,     │ │Programa/Preview, │ │JSON atômico por │
│cálculo efetivo  │ │transições,       │ │coleção + backup │
│e restauração    │ │consumo seguro    │ │e recuperação    │
└──┬──────────────┘ └───┬──────────────┘ └─────────────────┘
   │                    │
┌──▼────────────────────▼──────────────────────────────────┐
│                  MultiviewController                     │
│  Aplica show_in_multiview com proteção do Programa       │
│  via interface IMultiviewBackend                         │
└──┬───────────────────────────────────────────────────────┘
   │
   ├── Produção: ObsMultiviewBackend (obs_source_get_private_settings)
   └── Testes:   FakeMultiviewBackend (determinístico em memória)
```

## 2. Invariantes e Regras de Negócio

1. **Disponibilidade efetiva de uma cena `S`:**
   - Se `S` está **atualmente no Programa** → **protegida** (nunca ocultar enquanto estiver no ar).
   - Senão, se `S` está **consumida** → `disponível = false` (`show_in_multiview = false`), independentemente de quantos grupos estejam ativos.
   - Senão, se `S` pertence a pelo menos 1 grupo **ativo** → `disponível = true` (`show_in_multiview = true`).
   - Senão, se `S` pertence apenas a grupos **inativos** → `disponível = false` (`show_in_multiview = false`).
   - Se `S` **não pertence a nenhum grupo** → **não gerenciada** (o plugin nunca altera seu `show_in_multiview`).

2. **Reativação de grupo:**
   - Desativar e reativar um grupo **nunca** limpa o conjunto `consumed_scene_ids`.
   - Apenas o comando explícito `RESTAURAR CENAS UTILIZADAS` limpa o estado de consumo.

3. **Identidade estável de cena no OBS 27.2.4:**
   - Como `obs_source_get_uuid()` não existe no OBS 27.2.4, `CollectionManager` gera um UUID v4 persistido em `obs_source_get_private_settings(scene)["osgm_scene_id"]`.
   - Renomeações são capturadas via sinal `source_rename` e atualizam apenas `last_known_name`.

4. **Persistência segura:**
   - Arquivo único `config.json` no diretório retornado por `obs_module_config_path("config.json")`, contendo mapa `collections` isolado por nome de coleção.
   - Gravação atômica via arquivo temporário (`config.json.tmp`) + flush + backup (`config.json.bak`) + rename atômico.
   - Em caso de corrupção, o arquivo original é preservado como `config.json.corrupt.<epoch>` e o plugin tenta recuperar de `config.json.bak`.

5. **Concorrência:**
   - Todas as chamadas à Frontend API e à interface Qt ocorrem exclusivamente na thread principal do OBS.
   - Callbacks de sinal (`source_rename`, `source_remove`, `transition_start`, `transition_stop`) são despachados para a thread principal via `QMetaObject::invokeMethod(..., Qt::QueuedConnection)` antes de tocar estado Qt ou Frontend API.
