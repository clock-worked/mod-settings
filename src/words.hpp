// The page's own words in the game's languages. What a mod brings (its name, labels and help) stays as
// its author wrote it. Not checked by native speakers; corrections are welcome.
#pragma once

#include <cstdint>
#include <string_view>

namespace words {

enum class Han { Simplified, Traditional, Japanese }; // how to draw the letters these languages share

struct Words {
    const char* code;
    Han han;
    // rows
    const char *not_saved, *restart_needed, *reset, *reset_sure, *on, *off, *on_big, *off_big, *nothing;
    // the text on the right
    const char *reset_help, *not_saved_help, *until_restart, *after_restart;
    // the foot
    const char *closing, *failed, *automatic, *back, *change, *left_right, *put_back, *toggle, *select;
    // the question
    const char *lower_to, *applies_later, *quit_loses, *save_quit, *save_later, *lower_it, *keep;
};

inline constexpr Words kWords[] = {
    {"en", Han::Simplified,
     "Not saved yet", "Restart needed", "Reset to defaults", "Press again to reset this mod", "On", "Off", "ON", "OFF",
     "This mod has nothing to set right now.",
     "Puts every setting on this page back to how the mod came.",
     "Not saved yet: you are asked first when you leave this page.",
     "Restart needed. Until then the mod uses: {value}", "Applies after a restart.",
     "Saved. Closing the game...", "The last change could not be saved. vise.log says why.", "Changes are saved automatically.",
     "BACK", "CHANGE", "LEFT / RIGHT", "RESET", "TOGGLE", "SELECT",
     "Lower it to {value}?", "This applies after a restart.",
     "Save and quit closes the game. Progress since your last save is lost.",
     "Save and quit", "Save, quit later", "Lower it", "Keep {value}"},
    {"fr", Han::Simplified,
     "Pas encore enregistré", "Redémarrage requis", "Valeurs par défaut", "Appuyez encore pour réinitialiser", "Oui", "Non", "OUI", "NON",
     "Ce mod n'a rien à régler pour le moment.",
     "Remet tous les réglages de cette page à leur valeur d'origine.",
     "Pas encore enregistré : une question vous sera posée quand vous quitterez cette page.",
     "Redémarrage requis. D'ici là, le mod utilise : {value}", "Prend effet après un redémarrage.",
     "Enregistré. Fermeture du jeu...", "La dernière modification n'a pas pu être enregistrée. Voir vise.log.",
     "Les modifications sont enregistrées automatiquement.",
     "RETOUR", "MODIFIER", "GAUCHE / DROITE", "RÉINITIALISER", "ACTIVER", "CHOISIR",
     "Baisser à {value} ?", "Prend effet après un redémarrage.",
     "« Enregistrer et quitter » ferme le jeu. La progression depuis votre dernière sauvegarde sera perdue.",
     "Enregistrer et quitter", "Quitter plus tard", "Baisser", "Garder {value}"},
    {"de", Han::Simplified,
     "Noch nicht gespeichert", "Neustart nötig", "Auf Standard zurücksetzen", "Zum Zurücksetzen erneut drücken", "An", "Aus", "AN", "AUS",
     "Bei dieser Mod gibt es gerade nichts einzustellen.",
     "Setzt alle Einstellungen auf dieser Seite auf die Standardwerte der Mod zurück.",
     "Noch nicht gespeichert: Beim Verlassen dieser Seite wirst du erst gefragt.",
     "Neustart nötig. Bis dahin verwendet die Mod: {value}", "Gilt nach einem Neustart.",
     "Gespeichert. Das Spiel wird beendet...", "Die letzte Änderung konnte nicht gespeichert werden. Siehe vise.log.",
     "Änderungen werden automatisch gespeichert.",
     "ZURÜCK", "ÄNDERN", "LINKS / RECHTS", "ZURÜCKSETZEN", "UMSCHALTEN", "AUSWÄHLEN",
     "Auf {value} verringern?", "Das gilt nach einem Neustart.",
     "„Speichern & beenden“ schließt das Spiel. Der Fortschritt seit dem letzten Speichern geht verloren.",
     "Speichern & beenden", "Später beenden", "Verringern", "{value} behalten"},
    {"it", Han::Simplified,
     "Non ancora salvato", "Riavvio necessario", "Ripristina predefiniti", "Premi ancora per ripristinare", "Sì", "No", "SÌ", "NO",
     "Al momento questa mod non ha nulla da impostare.",
     "Riporta tutte le impostazioni di questa pagina ai valori originali della mod.",
     "Non ancora salvato: ti verrà chiesta conferma quando lasci questa pagina.",
     "Riavvio necessario. Fino ad allora la mod usa: {value}", "Ha effetto dopo un riavvio.",
     "Salvato. Chiusura del gioco...", "Impossibile salvare l'ultima modifica. Vedi vise.log.",
     "Le modifiche vengono salvate automaticamente.",
     "INDIETRO", "MODIFICA", "SINISTRA / DESTRA", "RIPRISTINA", "ATTIVA", "SELEZIONA",
     "Abbassare a {value}?", "Ha effetto dopo un riavvio.",
     "\"Salva ed esci\" chiude il gioco. I progressi dall'ultimo salvataggio andranno persi.",
     "Salva ed esci", "Salva, esci dopo", "Abbassa", "Mantieni {value}"},
    {"es", Han::Simplified,
     "Aún sin guardar", "Hay que reiniciar", "Restablecer valores", "Pulsa otra vez para restablecer", "Sí", "No", "SÍ", "NO",
     "Este mod no tiene nada que ajustar ahora mismo.",
     "Devuelve todos los ajustes de esta página a los valores originales del mod.",
     "Aún sin guardar: se te preguntará al salir de esta página.",
     "Hay que reiniciar. Hasta entonces, el mod usa: {value}", "Se aplica después de reiniciar.",
     "Guardado. Cerrando el juego...", "No se pudo guardar el último cambio. Consulta vise.log.",
     "Los cambios se guardan automáticamente.",
     "ATRÁS", "CAMBIAR", "IZQUIERDA / DERECHA", "RESTABLECER", "ACTIVAR", "ELEGIR",
     "¿Bajar a {value}?", "Se aplica después de reiniciar.",
     "«Guardar y salir» cierra el juego. Se perderá el progreso desde el último guardado.",
     "Guardar y salir", "Guardar, salir luego", "Bajar", "Mantener {value}"},
    {"pt-br", Han::Simplified,
     "Ainda não salvo", "É preciso reiniciar", "Restaurar padrões", "Pressione de novo para restaurar", "Sim", "Não", "SIM", "NÃO",
     "Este mod não tem nada para ajustar no momento.",
     "Volta todas as configurações desta página aos valores originais do mod.",
     "Ainda não salvo: você terá que confirmar ao sair desta página.",
     "É preciso reiniciar. Até lá, o mod usa: {value}", "Vale depois de reiniciar.",
     "Salvo. Fechando o jogo...", "Não foi possível salvar a última alteração. Veja vise.log.",
     "As alterações são salvas automaticamente.",
     "VOLTAR", "ALTERAR", "ESQUERDA / DIREITA", "RESTAURAR", "ATIVAR", "SELECIONAR",
     "Diminuir para {value}?", "Vale depois de reiniciar.",
     "\"Salvar e sair\" fecha o jogo. O progresso desde o último salvamento será perdido.",
     "Salvar e sair", "Salvar, sair depois", "Diminuir", "Manter {value}"},
    {"pl", Han::Simplified,
     "Jeszcze nie zapisano", "Wymaga ponownego uruchomienia", "Przywróć domyślne", "Naciśnij ponownie, aby przywrócić", "Wł.", "Wył.", "WŁ.", "WYŁ.",
     "Ten mod nie ma teraz nic do ustawienia.",
     "Przywraca wszystkie ustawienia na tej stronie do domyślnych wartości moda.",
     "Jeszcze nie zapisano: przy wychodzeniu z tej strony pojawi się pytanie.",
     "Wymaga ponownego uruchomienia. Do tego czasu mod używa: {value}", "Działa po ponownym uruchomieniu gry.",
     "Zapisano. Zamykanie gry...", "Nie udało się zapisać ostatniej zmiany. Zobacz vise.log.",
     "Zmiany są zapisywane automatycznie.",
     "WSTECZ", "ZMIEŃ", "LEWO / PRAWO", "PRZYWRÓĆ", "PRZEŁĄCZ", "WYBIERZ",
     "Zmniejszyć do {value}?", "Działa po ponownym uruchomieniu gry.",
     "„Zapisz i wyjdź” zamyka grę. Postępy od ostatniego zapisu zostaną utracone.",
     "Zapisz i wyjdź", "Zapisz, wyjdź później", "Zmniejsz", "Zostaw {value}"},
    {"ru", Han::Simplified,
     "Ещё не сохранено", "Нужен перезапуск", "Сбросить настройки", "Нажмите ещё раз для сброса", "Вкл.", "Выкл.", "ВКЛ.", "ВЫКЛ.",
     "У этого мода сейчас нечего настраивать.",
     "Возвращает все настройки на этой странице к исходным значениям мода.",
     "Ещё не сохранено: при выходе с этой страницы появится вопрос.",
     "Нужен перезапуск. До него мод использует: {value}", "Применится после перезапуска.",
     "Сохранено. Игра закрывается...", "Не удалось сохранить последнее изменение. Подробности в vise.log.",
     "Изменения сохраняются автоматически.",
     "НАЗАД", "ИЗМЕНИТЬ", "ВЛЕВО / ВПРАВО", "СБРОСИТЬ", "ПЕРЕКЛЮЧИТЬ", "ВЫБРАТЬ",
     "Уменьшить до {value}?", "Применится после перезапуска.",
     "«Сохранить и выйти» закрывает игру. Прогресс с последнего сохранения будет потерян.",
     "Сохранить и выйти", "Выйти позже", "Уменьшить", "Оставить {value}"},
    {"ko", Han::Simplified,
     "아직 저장되지 않음", "재시작 필요", "기본값으로 초기화", "한 번 더 누르면 초기화됩니다", "켜짐", "꺼짐", "켜짐", "꺼짐",
     "지금은 이 모드에서 설정할 항목이 없습니다.",
     "이 페이지의 모든 설정을 모드의 기본값으로 되돌립니다.",
     "아직 저장되지 않았습니다. 이 페이지를 나갈 때 먼저 확인합니다.",
     "재시작이 필요합니다. 그때까지 모드가 사용하는 값: {value}", "재시작 후에 적용됩니다.",
     "저장했습니다. 게임을 종료하는 중...", "마지막 변경 사항을 저장하지 못했습니다. vise.log를 확인하세요.",
     "변경 사항은 자동으로 저장됩니다.",
     "뒤로", "변경", "왼쪽 / 오른쪽", "초기화", "전환", "선택",
     "{value}(으)로 낮출까요?", "재시작 후에 적용됩니다.",
     "'저장 후 종료'를 선택하면 게임이 종료됩니다. 마지막 저장 이후의 진행 상황은 사라집니다.",
     "저장 후 종료", "저장, 나중에 종료", "낮추기", "{value} 유지"},
    {"ja", Han::Japanese,
     "未保存", "再起動が必要", "初期設定に戻す", "もう一度押すと初期設定に戻します", "オン", "オフ", "オン", "オフ",
     "このMODには現在、設定できる項目がありません。",
     "このページのすべての設定を、MODの初期設定に戻します。",
     "まだ保存されていません。このページを離れるときに確認します。",
     "再起動が必要です。それまでMODが使う値: {value}", "再起動後に反映されます。",
     "保存しました。ゲームを終了しています...", "最後の変更を保存できませんでした。vise.logを確認してください。",
     "変更は自動的に保存されます。",
     "戻る", "変更", "左 / 右", "リセット", "切り替え", "選択",
     "{value}に下げますか？", "再起動後に反映されます。",
     "「保存して終了」を選ぶとゲームが終了します。最後にセーブした後の進行状況は失われます。",
     "保存して終了", "保存して後で終了", "下げる", "{value}のまま"},
    {"zh-hans", Han::Simplified,
     "尚未保存", "需要重启", "恢复默认设置", "再按一次即可恢复默认", "开", "关", "开", "关",
     "此模组目前没有可设置的内容。",
     "将本页的所有设置恢复为模组的默认值。",
     "尚未保存：离开本页时会先询问你。",
     "需要重启。在此之前，模组使用：{value}", "重启后生效。",
     "已保存。正在关闭游戏...", "上次更改未能保存。原因见 vise.log。",
     "更改会自动保存。",
     "返回", "更改", "左 / 右", "恢复", "切换", "选择",
     "要降低到 {value} 吗？", "重启后生效。",
     "“保存并退出”会关闭游戏。上次存档后的进度将会丢失。",
     "保存并退出", "保存，稍后退出", "降低", "保持 {value}"},
    {"zh-hant", Han::Traditional,
     "尚未儲存", "需要重新啟動", "恢復預設設定", "再按一次即可恢復預設", "開", "關", "開", "關",
     "此模組目前沒有可設定的項目。",
     "將本頁的所有設定恢復為模組的預設值。",
     "尚未儲存：離開本頁時會先詢問你。",
     "需要重新啟動。在此之前，模組使用：{value}", "重新啟動後生效。",
     "已儲存。正在關閉遊戲...", "上次變更未能儲存。原因請見 vise.log。",
     "變更會自動儲存。",
     "返回", "變更", "左 / 右", "恢復", "切換", "選擇",
     "要降低到 {value} 嗎？", "重新啟動後生效。",
     "「儲存並退出」會關閉遊戲。上次存檔後的進度將會遺失。",
     "儲存並退出", "儲存，稍後退出", "降低", "維持 {value}"},
};
inline constexpr const Words& kEnglish = kWords[0];

// LOCALIZATION::GET_CURRENT_LANGUAGE gives the hash (joaat) of a language's code. Seen in the game: "en" and
// "fr". The other codes are the likely ones, the same as in Just Quit.
struct Code {
    std::string_view code;
    std::string_view words;
};
inline constexpr Code kCodes[] = {
    {"en", "en"}, {"en-us", "en"}, {"en-gb", "en"}, {"english", "en"}, {"american", "en"},
    {"fr", "fr"}, {"fr-fr", "fr"}, {"fr-ca", "fr"}, {"french", "fr"},
    {"de", "de"}, {"de-de", "de"}, {"german", "de"},
    {"it", "it"}, {"it-it", "it"}, {"italian", "it"},
    {"es", "es"}, {"es-es", "es"}, {"spanish", "es"}, {"es-mx", "es"}, {"es_mx", "es"}, {"es-419", "es"}, {"es_419", "es"},
    {"es-us", "es"}, {"es_us", "es"}, {"mexican", "es"},
    {"pt", "pt-br"}, {"pt-br", "pt-br"}, {"pt_br", "pt-br"}, {"pt-pt", "pt-br"}, {"portuguese", "pt-br"}, {"brazilian", "pt-br"},
    {"pl", "pl"}, {"pl-pl", "pl"}, {"polish", "pl"},
    {"ru", "ru"}, {"ru-ru", "ru"}, {"russian", "ru"},
    {"ko", "ko"}, {"ko-kr", "ko"}, {"kr", "ko"}, {"korean", "ko"},
    {"ja", "ja"}, {"ja-jp", "ja"}, {"jp", "ja"}, {"japanese", "ja"},
    {"zh", "zh-hans"}, {"zh-cn", "zh-hans"}, {"zh_cn", "zh-hans"}, {"zh-hans", "zh-hans"}, {"zh_hans", "zh-hans"},
    {"zhs", "zh-hans"}, {"chs", "zh-hans"}, {"cn", "zh-hans"}, {"chinesesimp", "zh-hans"}, {"chinese", "zh-hans"},
    {"zh-tw", "zh-hant"}, {"zh_tw", "zh-hant"}, {"zh-hant", "zh-hant"}, {"zh_hant", "zh-hant"}, {"zh-hk", "zh-hant"},
    {"zh_hk", "zh-hant"}, {"zht", "zh-hant"}, {"cht", "zh-hant"}, {"tw", "zh-hant"}, {"chinesetrad", "zh-hant"},
};

constexpr uint32_t joaat(std::string_view code)
{
    uint32_t h = 0;
    for (const char c : code) {
        h += static_cast<unsigned char>(c);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}

// The words for what the game answered, or nullptr for a language that is not listed.
constexpr const Words* of(uint32_t hash)
{
    for (const Code& code : kCodes)
        if (joaat(code.code) == hash)
            for (const Words& words : kWords)
                if (words.code == code.words)
                    return &words;
    return nullptr;
}

} // namespace words
