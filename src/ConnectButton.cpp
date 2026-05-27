#include <Geode/loader/SettingV3.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>
#include "RuntimeState.hpp"
#include "SessionManager.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/FLAlertLayer.hpp>

using namespace geode::prelude;

class ConnectButtonSetting : public SettingV3 {
public:
    static Result<std::shared_ptr<SettingV3>> parse(std::string const& key, std::string const& modID, matjson::Value const& json) {
        auto res = std::make_shared<ConnectButtonSetting>();
        auto root = checkJson(json, "ConnectButtonSetting");

        res->init(key, modID, root);
        res->parseNameAndDescription(root);
        res->parseEnableIf(root);

        return root.ok(std::static_pointer_cast<SettingV3>(res));
    }

    bool load(matjson::Value const& json) override {
        return true;
    }
    bool save(matjson::Value& json) const override {
        return true;
    }

    bool isDefaultValue() const override {
        return true;
    }
    void reset() override {}

    SettingNodeV3* createNode(float width) override;
};

class ConnectButtonSettingNode : public SettingNodeV3 {
protected:
    ButtonSprite* m_buttonSprite;
    CCMenuItemSpriteExtra* m_button;

    bool init(std::shared_ptr<ConnectButtonSetting> setting, float width) {
        if (!SettingNodeV3::init(setting, width))
            return false;

        m_buttonSprite = ButtonSprite::create("Connect", "goldFont.fnt", "GJ_button_01.png", .8f);
        m_buttonSprite->setScale(.7f);
        m_button = CCMenuItemSpriteExtra::create(
            m_buttonSprite, this, menu_selector(ConnectButtonSettingNode::onButton)
        );
        this->getButtonMenu()->addChildAtPosition(m_button, Anchor::Left);
        this->getButtonMenu()->setContentWidth(60);
        this->getButtonMenu()->updateLayout();

        this->updateState(nullptr);
        checkServer();

        this->schedule(schedule_selector(ConnectButtonSettingNode::checkVerification), 1.0f);
        updateButtonVisual();

        return true;
    }

        void updateButtonVisual(){
            switch (m_state){
                case ConnectState::Disconnected:
                    m_buttonSprite->setString("Connect");
                    m_buttonSprite->updateBGImage("GJ_button_01.png");
                    break;

                case ConnectState::Pending:
                    m_buttonSprite->setString("Verifying...");
                    m_buttonSprite->updateBGImage("GJ_button_05.png");
                    break;
                
                case ConnectState::Verified:
                    m_buttonSprite->setString("Disconnect");
                    m_buttonSprite->updateBGImage("GJ_button_06.png");
                    break;
                
                case ConnectState::Error:
                    m_buttonSprite->setString("Error - Retry");
                    m_buttonSprite->updateBGImage("GJ_button_04.png");
                    break;
            }
        }

    void checkServer(){
        try {
            auto res = web::WebRequest().getSync("http://79.72.19.222:3000/ping");
            RuntimeState::serverOnline = res.ok();

            if (res.ok()){
                log::info("online: true");
                pollStatus();
            } else {
                log::info("online: false");
                m_state = ConnectState::Error;
            }
        } catch (...) {
            log::info("online: false (exception)");
            m_state = ConnectState::Error;
        }
        updateButtonVisual();
    }

    void checkVerification(float){
        if (m_state != ConnectState::Pending){
            return;
        }

        pollStatus();
    }

    void onButton(CCObject*) {

        if (m_state == ConnectState::Pending){
            pollStatus();
            return;
        }

        if (m_state == ConnectState::Error){
            FLAlertLayer::create(
                "ERROR",
                "The server is likely offline or you are not connected to the internet",
                "OK"
            )->show();
            updateButtonVisual();
            checkServer();

            return;
        }

        if (m_state == ConnectState::Verified){
            auto streamer = Mod::get()->getSettingValue<std::string>("streamer");
            web::WebRequest().postSync("http://79.72.19.222:3000/disconnect/" + streamer);

            m_state = ConnectState::Disconnected;
            updateButtonVisual();
            RuntimeState::connected = false;

            FLAlertLayer::create(
                "Disconnected",
                "The mod has been disconnected from Twitch",
                "OK"
            )->show();

            return;
        }

        m_state = ConnectState::Pending;
        updateButtonVisual();

        this->runAction(CCRepeatForever::create(CCSequence::create(CCDelayTime::create(1.0f),
        CCCallFunc::create(this, callfunc_selector(ConnectButtonSettingNode::pollStatus)),nullptr)));

        FLAlertLayer::create(
            "Connecting...",
            "Type -verify in your Twitch chat to connect the mod",
            "OK"
        )->show();

        auto streamer = Mod::get()->getSettingValue<std::string>("streamer");
        web::WebRequest().postSync("http://79.72.19.222:3000/connect/" + streamer);
    }

    ~ConnectButtonSettingNode() {
        if (m_state == ConnectState::Pending) {
            auto streamer = Mod::get()->getSettingValue<std::string>("streamer");
            web::WebRequest().post("http://79.72.19.222:3000/cancel/" + streamer);
        }
    }

    enum class ConnectState {
        Disconnected, Pending, Verified, Error
    };

    ConnectState m_state = ConnectState::Disconnected;

    void pollStatus() {
        auto streamer = Mod::get()->getSettingValue<std::string>("streamer");

        try {
            auto res = web::WebRequest().getSync("http://79.72.19.222:3000/status/" + streamer);
            if (!res.ok()){
                m_state = ConnectState::Error;
                updateButtonVisual();
                return;
            }

            auto jsonRes = res.json();
            if (!jsonRes) {
                m_state = ConnectState::Error;
                updateButtonVisual();
                return;
            }

            auto json = jsonRes.unwrap();
            auto stateRes = json["state"].asString();
            if (!stateRes) return;

            std::string state = stateRes.unwrap();

            if (state == "VERIFIED" || state == "ACTIVE") {
                m_state = ConnectState::Verified;
                RuntimeState::connected = true;
                this->stopAllActions();

                auto streamer = Mod::get()->getSettingValue<std::string>("streamer");
                SessionManager::fetchSessionToken(streamer);
            }
            else if (state == "PENDING") {
                m_state = ConnectState::Pending;
                RuntimeState::connected = false;
            }
            else {
                m_state = ConnectState::Disconnected;
                RuntimeState::connected = false;
            }

            updateButtonVisual();
        }
        catch (...) {
            m_state = ConnectState::Error;
            RuntimeState::connected = false;
            updateButtonVisual();
        }
    }

    void updateState(CCNode*) override {
        static float timer = 0;
        timer += 1;

        if (timer >= 600) {
            timer = 0;
            pollStatus();
        }

        updateButtonVisual();
    }
    void onCommit() override {}
    void onResetToDefault() override {}

public:
    static ConnectButtonSettingNode* create(std::shared_ptr<ConnectButtonSetting> setting, float width) {
        auto ret = new ConnectButtonSettingNode();
        if (ret->init(setting, width)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    bool hasUncommittedChanges() const override {
        return false;
    }
    bool hasNonDefaultValue() const override {
        return false;
    }
};

SettingNodeV3* ConnectButtonSetting::createNode(float width) {
    return ConnectButtonSettingNode::create(
        std::static_pointer_cast<ConnectButtonSetting>(shared_from_this()),
        width
    );
}

$on_mod(Loaded) {
    Mod::get()->registerCustomSettingType("connect-button", &ConnectButtonSetting::parse);
}
