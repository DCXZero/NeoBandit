; SPDX-License-Identifier: GPL-3.0-or-later
; The app's languages. Windows' own is used, or English, the first one. The rest of the texts are NSIS's.
!macro language NAME SHORTCUT CLOSE KEPT
    !insertmacro MUI_LANGUAGE "${NAME}"
    LangString DESKTOP_SHORTCUT ${LANG_${NAME}} "${SHORTCUT}"
    LangString CLOSE_FIRST ${LANG_${NAME}} "${CLOSE}"
    LangString FILES_KEPT ${LANG_${NAME}} "${KEPT}"
!macroend
!insertmacro language English "Create a shortcut on the desktop" \
    "NeoBandit is open. Close it, then choose Retry." \
    "NeoBandit will be removed from this computer. Your games, saves and settings, in Documents > NeoBandit, will stay."
!insertmacro language Afrikaans "Skep 'n kortpad op die werkskerm" \
    "NeoBandit is oop. Maak dit toe en kies dan Herprobeer." \
    "NeoBandit sal van hierdie rekenaar verwyder word. Jou speletjies, gestoorde spele en instellings, in Dokumente > NeoBandit, sal bly."
!insertmacro language Arabic "إنشاء اختصار على سطح المكتب" \
    "NeoBandit مفتوح. أغلقه ثم اختر إعادة المحاولة." \
    "ستتم إزالة NeoBandit من هذا الكمبيوتر. ستبقى ألعابك وملفات الحفظ والإعدادات الموجودة في المستندات > NeoBandit."
!insertmacro language Catalan "Crea una drecera a l'escriptori" \
    "NeoBandit està obert. Tanqueu-lo i trieu Reintenta." \
    "NeoBandit se suprimirà d'aquest ordinador. Els vostres jocs, partides i configuració, a Documents > NeoBandit, es conservaran."
!insertmacro language Czech "Vytvořit zástupce na ploše" \
    "NeoBandit je spuštěný. Zavřete ho a zvolte Opakovat." \
    "NeoBandit bude z tohoto počítače odebrán. Vaše hry, uložené pozice a nastavení ve složce Dokumenty > NeoBandit zůstanou."
!insertmacro language Danish "Opret en genvej på skrivebordet" \
    "NeoBandit er åben. Luk den, og vælg derefter Prøv igen." \
    "NeoBandit fjernes fra denne computer. Dine spil, gemte spil og indstillinger i Dokumenter > NeoBandit bliver liggende."
!insertmacro language German "Verknüpfung auf dem Desktop erstellen" \
    "NeoBandit ist geöffnet. Schließen Sie es und wählen Sie dann Wiederholen." \
    "NeoBandit wird von diesem Computer entfernt. Ihre Spiele, Spielstände und Einstellungen unter Dokumente > NeoBandit bleiben erhalten."
!insertmacro language Greek "Δημιουργία συντόμευσης στην επιφάνεια εργασίας" \
    "Το NeoBandit είναι ανοιχτό. Κλείστε το και επιλέξτε Επανάληψη." \
    "Το NeoBandit θα αφαιρεθεί από αυτόν τον υπολογιστή. Τα παιχνίδια, οι αποθηκεύσεις και οι ρυθμίσεις σας, στα Έγγραφα > NeoBandit, θα παραμείνουν."
!insertmacro language Spanish "Crear un acceso directo en el escritorio" \
    "NeoBandit está abierto. Ciérralo y elige Reintentar." \
    "NeoBandit se quitará de este equipo. Tus juegos, partidas guardadas y ajustes, en Documentos > NeoBandit, se conservarán."
!insertmacro language Finnish "Luo pikakuvake työpöydälle" \
    "NeoBandit on auki. Sulje se ja valitse sitten Yritä uudelleen." \
    "NeoBandit poistetaan tästä tietokoneesta. Pelisi, tallennuksesi ja asetuksesi kansiossa Tiedostot > NeoBandit säilyvät."
!insertmacro language French "Créer un raccourci sur le bureau" \
    "NeoBandit est ouvert. Fermez-le, puis choisissez Réessayer." \
    "NeoBandit sera supprimé de cet ordinateur. Vos jeux, sauvegardes et paramètres, dans Documents > NeoBandit, seront conservés."
!insertmacro language Hebrew "יצירת קיצור דרך בשולחן העבודה" \
    "NeoBandit פתוח. יש לסגור אותו ואז לבחור בניסיון חוזר." \
    "NeoBandit יוסר מהמחשב הזה. המשחקים, השמירות וההגדרות שלך, בתיקייה מסמכים > NeoBandit, יישארו."
!insertmacro language Hungarian "Parancsikon létrehozása az asztalon" \
    "A NeoBandit meg van nyitva. Zárja be, majd válassza az Ismét lehetőséget." \
    "A NeoBandit el lesz távolítva erről a számítógépről. A játékai, mentései és beállításai a Dokumentumok > NeoBandit mappában megmaradnak."
!insertmacro language Italian "Crea un collegamento sul desktop" \
    "NeoBandit è aperto. Chiudilo, poi scegli Riprova." \
    "NeoBandit verrà rimosso da questo computer. I tuoi giochi, salvataggi e impostazioni, in Documenti > NeoBandit, resteranno."
!insertmacro language Japanese "デスクトップにショートカットを作成する" \
    "NeoBandit が開いています。閉じてから［再試行］を選んでください。" \
    "このコンピューターから NeoBandit を削除します。「ドキュメント」>「NeoBandit」にあるゲーム、セーブデータ、設定は残ります。"
!insertmacro language Korean "바탕 화면에 바로 가기 만들기" \
    "NeoBandit이 열려 있습니다. 닫은 다음 다시 시도를 선택하세요." \
    "이 컴퓨터에서 NeoBandit을 제거합니다. 문서 > NeoBandit에 있는 게임, 저장 파일, 설정은 그대로 남습니다."
!insertmacro language Norwegian "Lag en snarvei på skrivebordet" \
    "NeoBandit er åpen. Lukk den, og velg deretter Prøv på nytt." \
    "NeoBandit fjernes fra denne datamaskinen. Spillene, lagringene og innstillingene dine i Dokumenter > NeoBandit blir værende."
!insertmacro language Dutch "Snelkoppeling op het bureaublad maken" \
    "NeoBandit is geopend. Sluit het en kies dan Opnieuw proberen." \
    "NeoBandit wordt van deze computer verwijderd. Je games, opgeslagen games en instellingen in Documenten > NeoBandit blijven staan."
!insertmacro language Polish "Utwórz skrót na pulpicie" \
    "NeoBandit jest otwarty. Zamknij go, a potem wybierz Ponów próbę." \
    "NeoBandit zostanie usunięty z tego komputera. Twoje gry, zapisy i ustawienia w folderze Dokumenty > NeoBandit pozostaną."
!insertmacro language PortugueseBR "Criar um atalho na área de trabalho" \
    "O NeoBandit está aberto. Feche-o e escolha Repetir." \
    "O NeoBandit será removido deste computador. Seus jogos, saves e configurações, em Documentos > NeoBandit, serão mantidos."
!insertmacro language Portuguese "Criar um atalho no ambiente de trabalho" \
    "O NeoBandit está aberto. Feche-o e escolha Repetir." \
    "O NeoBandit será removido deste computador. Os seus jogos, gravações e definições, em Documentos > NeoBandit, serão mantidos."
!insertmacro language Romanian "Creează o comandă rapidă pe desktop" \
    "NeoBandit este deschis. Închideți-l, apoi alegeți Reîncercare." \
    "NeoBandit va fi eliminat de pe acest computer. Jocurile, salvările și setările din Documente > NeoBandit vor rămâne."
!insertmacro language Russian "Создать ярлык на рабочем столе" \
    "NeoBandit открыт. Закройте его и нажмите «Повтор»." \
    "NeoBandit будет удалён с этого компьютера. Ваши игры, сохранения и настройки в папке Документы > NeoBandit останутся."
!insertmacro language Serbian "Направи пречицу на радној површини" \
    "NeoBandit је отворен. Затворите га, па изаберите „Покушај поново“." \
    "NeoBandit ће бити уклоњен са овог рачунара. Ваше игре, сачуване позиције и подешавања у фасцикли Документи > NeoBandit остају."
!insertmacro language Swedish "Skapa en genväg på skrivbordet" \
    "NeoBandit är öppet. Stäng det och välj sedan Försök igen." \
    "NeoBandit tas bort från den här datorn. Dina spel, sparfiler och inställningar i Dokument > NeoBandit finns kvar."
!insertmacro language Turkish "Masaüstünde kısayol oluştur" \
    "NeoBandit açık. Kapatıp Yeniden Dene'yi seçin." \
    "NeoBandit bu bilgisayardan kaldırılacak. Belgeler > NeoBandit içindeki oyunlarınız, kayıtlarınız ve ayarlarınız kalacak."
!insertmacro language Ukrainian "Створити ярлик на робочому столі" \
    "NeoBandit відкрито. Закрийте його, а потім виберіть «Повторити»." \
    "NeoBandit буде видалено з цього комп'ютера. Ваші ігри, збереження та налаштування в папці Документи > NeoBandit залишаться."
!insertmacro language Vietnamese "Tạo lối tắt trên màn hình nền" \
    "NeoBandit đang mở. Hãy đóng ứng dụng rồi chọn Thử lại." \
    "NeoBandit sẽ bị gỡ khỏi máy tính này. Trò chơi, bản lưu và cài đặt của bạn trong Tài liệu > NeoBandit sẽ được giữ lại."
!insertmacro language SimpChinese "在桌面上创建快捷方式" \
    "NeoBandit 正在运行。请先关闭它，然后选择“重试”。" \
    "将从此电脑中移除 NeoBandit。“文档”>“NeoBandit”中的游戏、存档和设置会保留。"
!insertmacro language TradChinese "在桌面上建立捷徑" \
    "NeoBandit 正在執行。請先關閉它，然後選擇「重試」。" \
    "將從這部電腦移除 NeoBandit。「文件」>「NeoBandit」中的遊戲、存檔和設定會保留。"
