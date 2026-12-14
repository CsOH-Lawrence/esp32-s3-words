// SPDX-License-Identifier: MIT
#pragma once
#include <functional>
#include <map>
#include <string>

#include "systems/phone/esp_brookesia_phone_app.hpp"
#include "vocab_audio.hpp"
#include "vocab_data.hpp"
#include "vocab_engine.hpp"
#include "vocab_net.hpp"
#include "vocab_store.hpp"
#include "blocks_buttons.hpp"

namespace esp_brookesia::apps {

class WordsApp : public systems::phone::App {
public:
    static WordsApp *requestInstance();
    void handleAction(int action);
    void handleJob(int kind, const std::string &arg);
    void postUi(std::function<void()> fn);

protected:
    WordsApp();
    bool init() override;
    bool run() override;
    bool back() override;
    bool pause() override;
    bool resume() override;
    bool close() override;

private:
    enum Page { PageHome, PageStudy, PageBook, PageSettings, PageCount };
    enum Phase { PhaseIdle, PhaseQuestion, PhaseAnswer };
    enum Action {
        ActHome = 1, ActStart, ActQuickReview, ActNotebook, ActTabHome, ActTabBook, ActTabSettings,
        ActAnswer0, ActAnswer1, ActAnswer2, ActAnswer3, ActContinue, ActSpeak, ActAi,
        ActQuit, ActSpellSubmit, ActHint, ActScan, ActDownload, ActBookPrev, ActBookNext,
        ActFilterAll, ActFilterDue, ActFilterMastered, ActEditUrl, ActEditKey, ActApplyUrl,
        ActApplyKey, ActReset, ActUseBuiltin, ActWifiCancel, ActWifiJoin, ActModalClose,
        ActVolDown, ActVolUp, ActNewDown, ActNewUp, ActToggleAudio, ActToggleAi, ActAiRefresh,
    };

    struct Binding { WordsApp *app; int action; };

    // ---- pages -----------------------------------------------------------
    void buildUi();
    void buildHomePage();
    void buildStudyPage();
    void buildBookPage();
    void buildSettingsPage();
    void ensurePage(Page page);
    void dropPage(Page page);
    void showPage(Page page);
    void refreshHome();
    void refreshBook(int page);
    void refreshSettings();

    // ---- study -----------------------------------------------------------
    void startSession(bool reviewOnly);
    void nextQuestion();
    void renderQuestion();
    void renderAnswer(bool correct);
    void scheduleAnswer(bool correct);
    void submitChoice(int slot);
    void submitSpelling();
    void speakCurrent();
    void finishSession();
    void saveProgress();
    void updateStats(bool correct);
    void pollKeys();
    void handleKeys(uint8_t events);
    void markSelection();

    // ---- modals / jobs ---------------------------------------------------
    void openModal(const char *title, int height);
    void closeModal();
    void showWifiScan();
    void showWifiPassword(const char *ssid);
    void showTextInput(const char *title, const std::string &value, int action, bool secret);
    void showAiPanel();
    void toast(const char *text);
    void queueJob(int kind, std::string arg);
    void setBusy(const char *text);
    void clearBusy();

    // ---- helpers ---------------------------------------------------------
    lv_obj_t *card(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color, int radius);
    lv_obj_t *label(lv_obj_t *parent, const char *text, int x, int y, const lv_font_t *font, uint32_t color);
    lv_obj_t *wrapLabel(lv_obj_t *parent, const char *text, int x, int y, int w, const lv_font_t *font, uint32_t color);
    lv_obj_t *button(lv_obj_t *parent, const char *text, int x, int y, int w, int h, int action, uint32_t bg,
                     uint32_t fg, const lv_font_t *font = nullptr);
    lv_obj_t *iconButton(lv_obj_t *parent, const char *symbol, int x, int y, int w, int h, int action, uint32_t bg);
    void bind(lv_obj_t *obj, int action, lv_event_code_t code = LV_EVENT_CLICKED);
    static void eventCb(lv_event_t *event);
    const char *modeName(uint8_t mode) const;

    // ---- state -----------------------------------------------------------
    vocab::Bank bank_;
    vocab::Engine engine_;
    vocab::Card card_{};
    std::map<std::string, std::string> aiCache_;
    std::string pendingText_;

    lv_obj_t *pages_[PageCount]{};
    lv_obj_t *toastLabel_ = nullptr, *modalRoot_ = nullptr, *busyLabel_ = nullptr;
    lv_timer_t *toastTimer_ = nullptr, *answerTimer_ = nullptr;
    lv_obj_t *inputBox_ = nullptr, *pendingList_ = nullptr, *pendingTextLabel_ = nullptr;
    int pendingAction_ = 0;

    // home widgets
    blocks::Buttons buttons_;
    lv_timer_t *keyTimer_ = nullptr;
    bool keysActive_ = false;
    int selectedOption_ = 0;
    lv_obj_t *homeBook_ = nullptr, *homeDay_ = nullptr, *homeNew_ = nullptr, *homeDue_ = nullptr;
    lv_obj_t *homeBar_ = nullptr, *homeProgress_ = nullptr;
    lv_obj_t *homeMastered_ = nullptr, *homeLearning_ = nullptr, *homeStreak_ = nullptr;

    // study widgets
    lv_obj_t *studyCard_ = nullptr, *studyMode_ = nullptr, *studyPrompt_ = nullptr, *studySub_ = nullptr;
    lv_obj_t *studyProgress_ = nullptr, *studyCount_ = nullptr;
    lv_obj_t *optionList_ = nullptr;
    lv_obj_t *optionBtn_[4]{}, *optionLabel_[4]{};
    lv_obj_t *studyPlay_ = nullptr, *spellArea_ = nullptr, *spellInput_ = nullptr, *keyboard_ = nullptr;
    lv_obj_t *answerPanel_ = nullptr, *answerWord_ = nullptr, *answerIpa_ = nullptr;
    lv_obj_t *answerMean_ = nullptr, *answerExample_ = nullptr, *answerVerdict_ = nullptr;
    lv_obj_t *btnSpeak_ = nullptr, *btnAi_ = nullptr, *btnContinue_ = nullptr, *btnHint_ = nullptr;

    // book widgets
    lv_obj_t *bookList_ = nullptr, *bookPageLabel_ = nullptr;
    int bookPage_ = 0, bookFilter_ = 0;

    // settings widgets
    lv_obj_t *setWifi_ = nullptr, *setBook_ = nullptr, *setUrl_ = nullptr, *setVolume_ = nullptr;
    lv_obj_t *setDaily_ = nullptr, *setAi_ = nullptr, *setAudio_ = nullptr, *setFs_ = nullptr;

    Page page_ = PageHome;
    Phase phase_ = PhaseIdle;
    bool uiAlive_ = false;
    bool dirty_ = false;
    bool answerPending_ = false;
    bool answerCorrect_ = false;
    bool reviewOnly_ = false;
};

}  // namespace esp_brookesia::apps
