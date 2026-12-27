# Compatibilidade com a API do OBS Studio 27.2.4

**Projeto:** OBS Scene Groups Manager  
**Versão:** 1.0.0  
**Alvo obrigatório:** OBS Studio 27.2.4 (Windows 10/11, Qt 5.15.2, CMake >= 3.16, C++17)  
**Repositório oficial de referência:** `https://github.com/obsproject/obs-studio/tree/27.2.4`

> **Nota de verificação:** Os cabeçalhos e comportamentos abaixo foram verificados por consulta pública ao código-fonte e documentação oficial do OBS Studio 27.2.4 (`libobs/obs.h`, `libobs/obs-module.h`, `UI/obs-frontend-api/obs-frontend-api.h`, `UI/multiview.cpp` / `frontend/components/Multiview.cpp`). Como este ambiente de desenvolvimento não possui o tarball local de headers do OBS 27.2.4 nem Visual Studio/MSVC/Qt 5.15.2 instalados, a compilação final da DLL para Windows deve ser validada em máquina Windows com o ambiente descrito em `docs/INSTALLATION.md`.

---

## 1. Funções da API utilizadas e comprovadas no OBS 27.2.4

### 1.1. `libobs` (`obs.h` / `obs-module.h`)

| Função / Macro | Cabeçalho | Disponível no 27.2.4 | Posse de Referência / Thread | Uso no Plugin |
| --- | --- | --- | --- | --- |
| `OBS_DECLARE_MODULE()` | `obs-module.h` | Sim | Ciclo de vida do módulo | Declara exports do plugin |
| `OBS_MODULE_USE_DEFAULT_LOCALE(...)` | `obs-module.h` | Sim | Ciclo de vida do módulo | Localização `pt-BR.ini` / `en-US.ini` |
| `obs_module_get_config_path(module, file)` / `obs_module_config_path(file)` | `obs.h` / `obs-module.h` | Sim | Retorna `char*` — liberar com `bfree()` | Caminho do `config.json` do plugin |
| `obs_source_get_private_settings(source)` | `obs.h` | Sim | Retorna `obs_data_t*` incrementado — liberar com `obs_data_release()` | Lê/grava `"show_in_multiview"` e `"osgm_scene_id"` |
| `obs_data_set_default_bool(data, name, val)` | `obs-data.h` | Sim | Emprestado | Inicializa default `true` para `"show_in_multiview"` |
| `obs_data_get_bool(data, name)` | `obs-data.h` | Sim | Emprestado | Consulta `"show_in_multiview"` |
| `obs_data_set_bool(data, name, val)` | `obs-data.h` | Sim | Emprestado | Atualiza `"show_in_multiview"` |
| `obs_data_get_string(data, name)` / `obs_data_set_string(data, name, val)` | `obs-data.h` | Sim | `get_string` retorna ponteiro interno válido enquanto `data` existir | Armazena UUID estável `"osgm_scene_id"` na cena |
| `obs_source_get_name(source)` | `obs.h` | Sim | Ponteiro interno válido enquanto source existir | Nome de exibição da cena |
| `obs_source_get_type(source)` | `obs.h` | Sim | Sem posse | Verifica `OBS_SOURCE_TYPE_SCENE` / `OBS_SOURCE_TYPE_TRANSITION` |
| `obs_source_release(source)` | `obs.h` | Sim | Libera referência | Previne vazamento de memória |
| `obs_get_output_source(channel)` | `obs.h` | Sim | Retorna `obs_source_t*` incrementado — liberar com `obs_source_release()` | Confirma fonte/transição real no canal de saída `0` (Programa) |
| `obs_transition_get_active_source(transition)` | `obs.h` | Sim | Retorna `obs_source_t*` incrementado — liberar com `obs_source_release()` | Confirma cena ativa durante/após transição |
| `obs_transition_get_source(transition, target)` | `obs.h` | Sim | Retorna `obs_source_t*` incrementado — liberar com `obs_source_release()` | Inspeciona `OBS_TRANSITION_SOURCE_A` (origem) e `OBS_TRANSITION_SOURCE_B` (destino) |
| `obs_get_signal_handler()` | `obs.h` | Sim | Ponteiro global (não liberar) | Conecta `source_rename` e `source_remove` |
| `obs_source_get_signal_handler(source)` | `obs.h` | Sim | Ponteiro interno (não liberar) | Conecta `transition_start` e `transition_stop` na transição ativa |
| `signal_handler_connect` / `signal_handler_disconnect` | `callback/signal.h` | Sim | Desconectar antes de destruir / trocar transição | Rastreamento seguro de sinais |
| `calldata_ptr` / `calldata_string` | `callback/calldata.h` | Sim | Emprestado durante o callback | Leitura de parâmetros de sinais |
| `bfree(ptr)` | `util/bmem.h` | Sim | Libera strings alocadas por `obs_*` | Libera caminhos e nomes de coleção |

### 1.2. Frontend API (`obs-frontend-api.h`)

| Função / Evento | Cabeçalho | Disponível no 27.2.4 | Posse de Referência / Thread | Uso no Plugin |
| --- | --- | --- | --- | --- |
| `obs_frontend_add_dock(void *dock)` | `obs-frontend-api.h` | Sim (API 27.x) | Recebe `QDockWidget*` com parent na `MainWindow`; retorna `void*` (`QAction*`) | Registra o dock nativo `SCENE GROUPS MANAGER` |
| `obs_frontend_get_main_window()` | `obs-frontend-api.h` | Sim | Ponteiro emprestado (`QMainWindow*`) | Parent do dock e diálogos modais |
| `obs_frontend_get_scenes(struct obs_frontend_source_list *sources)` | `obs-frontend-api.h` | Sim | Liberar com `obs_frontend_source_list_free(&sources)` | Enumera todas as cenas da coleção ativa |
| `obs_frontend_get_current_scene()` | `obs-frontend-api.h` | Sim | Retorna `obs_source_t*` incrementado — liberar com `obs_source_release()` | Cena atualmente no Programa |
| `obs_frontend_get_current_preview_scene()` | `obs-frontend-api.h` | Sim | Retorna `obs_source_t*` incrementado ou `NULL` — liberar com `obs_source_release()` | Cena atualmente no Preview (apenas Studio Mode ativo) |
| `obs_frontend_preview_program_mode_active()` | `obs-frontend-api.h` | Sim | Thread principal UI | Diferencia Studio Mode ON/OFF |
| `obs_frontend_get_current_transition()` | `obs-frontend-api.h` | Sim | Retorna `obs_source_t*` incrementado — liberar com `obs_source_release()` | Conecta sinais da transição ativa |
| `obs_frontend_get_transition_duration()` | `obs-frontend-api.h` | Sim | Thread principal UI | Diagnóstico / janela de transição |
| `obs_frontend_get_current_scene_collection()` | `obs-frontend-api.h` | Sim | Retorna `char*` — liberar com `bfree()` | Chave de isolamento por coleção |
| `obs_frontend_add_event_callback` / `obs_frontend_remove_event_callback` | `obs-frontend-api.h` | Sim | Remover no `obs_module_unload` | Recebe eventos de ciclo de vida |
| `OBS_FRONTEND_EVENT_SCENE_CHANGED` | `obs-frontend-api.h` | Sim | Thread principal | Confirma mudança de Programa (emitido em `OBSBasic::TransitionStopped`) |
| `OBS_FRONTEND_EVENT_TRANSITION_STOPPED` | `obs-frontend-api.h` | Sim | Thread principal | Confirma fim de transição |
| `OBS_FRONTEND_EVENT_TRANSITION_CHANGED` | `obs-frontend-api.h` | Sim | Thread principal | Reanexa sinais à nova transição ativa |
| `OBS_FRONTEND_EVENT_PREVIEW_SCENE_CHANGED` | `obs-frontend-api.h` | Sim | Thread principal | Atualiza destaque de Preview sem consumir |
| `OBS_FRONTEND_EVENT_STUDIO_MODE_ENABLED` / `DISABLED` | `obs-frontend-api.h` | Sim | Thread principal | Sincroniza estado Studio Mode |
| `OBS_FRONTEND_EVENT_SCENE_LIST_CHANGED` | `obs-frontend-api.h` | Sim | Thread principal | Ressincroniza cenas disponíveis/inexistentes |
| `OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGING` / `CHANGED` / `CLEANUP` | `obs-frontend-api.h` | Sim | Thread principal | Salva/carrega perfil isolado da coleção sem falsos consumos |
| `OBS_FRONTEND_EVENT_FINISHED_LOADING` | `obs-frontend-api.h` | Sim | Thread principal | Define baseline do Programa sem consumir |
| `OBS_FRONTEND_EVENT_EXIT` | `obs-frontend-api.h` | Sim | Thread principal | Persiste estado e desativa consumo durante shutdown |

---

## 2. APIs de versões MAIS RECENTES intencionalmente NÃO utilizadas

| API | Introduzida em | Motivo da exclusão no 27.2.4 | Solução compatível adotada |
| --- | --- | --- | --- |
| `obs_source_get_uuid()` / `obs_get_source_by_uuid()` | OBS 29.1 | **Inexistente** no OBS 27.2.4 | UUID estável próprio (`"osgm_scene_id"`) persistido em `obs_source_get_private_settings(scene)` + `last_known_name` como fallback |
| `obs_frontend_add_dock_by_id()` | OBS 30.0 | **Inexistente** no OBS 27.2.4 | `obs_frontend_add_dock(QDockWidget *)` (API oficial do 27.2.4) |
| Qt 6 APIs | OBS 28.0 | OBS 27.2.4 usa **Qt 5.15.2** | Código Qt estritamente compatível com Qt 5.15.2 |
| `OBS_FRONTEND_EVENT_TRANSITION_DURATION_CHANGED` | Versões posteriores (não exigido) | Desnecessário | Não utilizado |

---

## 3. Investigação da Múltipla Tela nativa (`show_in_multiview`)

### 3.1. Onde `show_in_multiview` é armazenada
Em cada cena (`obs_source_t*` de tipo cena), a flag booleana `"show_in_multiview"` é armazenada em seus **private settings** (`obs_source_get_private_settings(src)`). Esses dados são automaticamente persistidos junto à coleção de cenas pelo próprio OBS Studio.

### 3.2. Como a Múltipla Tela nativa lê a propriedade
No componente `Multiview` (`UI/multiview.cpp` / `frontend/components/Multiview.cpp`), ao montar/atualizar a lista de cenas exibidas na grade (`multiviewScenes` e `multiviewLabels`), o OBS executa:

```cpp
obs_source_t *src = scenes.sources.array[i++];
OBSDataAutoRelease data = obs_source_get_private_settings(src);
obs_data_set_default_bool(data, "show_in_multiview", true);
if (!obs_data_get_bool(data, "show_in_multiview")) {
    continue;
}
```

### 3.3. Limitação REAL comprovada no OBS Studio 27.2.4
A API pública `obs-frontend-api.h` do OBS 27.2.4 **não expõe uma função pública** para forçar `OBSProjector::UpdateMultiview()` a reconstruir imediatamente `multiviewScenes` / `multiviewLabels`.

- Alterar `obs_data_set_bool(priv, "show_in_multiview", value)` **grava imediatamente** o novo estado nos private settings da cena.
- Entretanto, **sem um rebuild disparado pelo frontend**, uma janela de Multiview já aberta no OBS 27.2.4 pode não refletir instantaneamente a remoção/adição da miniatura até que o Multiview seja atualizado pelo próprio OBS (evento interno que reconstrói `UpdateMultiview()`, abertura/reabertura do projetor Multiview, etc.).

### 3.4. Estratégia segura adotada (sem patch binário, sem injeção, sem risco à live)
O módulo `MultiviewController` implementa uma estratégia transparente em camadas:

1. **Gravação imediata** de `"show_in_multiview"` via `obs_source_get_private_settings` + `obs_data_set_bool` (sempre executada na thread principal).
2. **Proteção absoluta do Programa:** antes de ocultar qualquer cena, verifica se ela é a cena atualmente transmitida no Programa. Se for, **não altera** para oculto enquanto estiver no ar.
3. **Tentativa opcional não invasiva de refresh (`QtProbe`):** se o modo `SafeQtWindowRefresh` estiver ativo nas Configurações, localiza janelas `QWidget` de topo que pareçam projetores de Multiview e tenta apenas métodos Qt seguros (`QMetaObject::invokeMethod(..., "UpdateMultiview", Qt::QueuedConnection)` — que falha com segurança se o método não for um slot Qt — seguido de `update()`). **Não acessa ABI privada, vtables ou ponteiros internos do `OBSBasic`.**
4. **Sinalização honesta na interface:** se nenhum hook público confirmar o rebuild imediato, o dock exibe o aviso não intrusivo *"Alterações salvas — atualize o projetor Multiview caso uma cena não suma imediatamente"* e oferece ação manual de instrução/reabertura (nunca fecha/reabre automaticamente um projetor em transmissão ao vivo).

---

## 4. Rastreamento Programa vs. Preview (Studio Mode ON/OFF)

1. `OBS_FRONTEND_EVENT_SCENE_CHANGED` no OBS 27.2.4 é disparado dentro de `OBSBasic::TransitionStopped()`, ou seja, **após o encerramento da transição** (incluindo transições longas/Stinger).
2. Ainda assim, casos de borda no Studio Mode (transições interrompidas, T-bar revertido, cliques recusados durante transição ativa) exigem dupla confirmação:
   - `obs_frontend_get_current_scene()` é cruzado com `obs_get_output_source(0)` + `obs_transition_get_active_source()`.
   - A cena **anterior** somente é consumida quando:
     1. O plugin já concluiu o carregamento (`is_ready == true`).
     2. Não está em troca de coleção nem encerramento.
     3. A transição foi efetivamente finalizada.
     4. A nova cena confirmada no Programa é **diferente** da cena anterior.
     5. A cena anterior **não** é a cena atual no Programa.
3. `OBS_FRONTEND_EVENT_PREVIEW_SCENE_CHANGED` **nunca** marca cenas como consumidas.
4. No `obs_module_unload()` / `OBS_FRONTEND_EVENT_EXIT`, o plugin desliga o rastreador antes de salvar, impedindo consumo indevido da cena que estava no ar ao fechar o OBS.
