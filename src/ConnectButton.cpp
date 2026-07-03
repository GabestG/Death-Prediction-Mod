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

/*
    This code handles the logic of the connect button which is in the mod settings. 
    It polls the server status while waiting for verification. 
    Then it connects the mod to a streamer and updates the button to display the connection state.
    The server handles connection to chat, connection states and messages to the chat.
*/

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

        auto streamer = Mod::get()->getSettingValue<std::string>("streamer");
        RuntimeState::activeStreamer = streamer;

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

    // polls server while pending and stops when verified or disconnected 
    void checkVerification(float){
        if (m_state != ConnectState::Pending){
            this->unschedule(schedule_selector(ConnectButtonSettingNode::checkVerification));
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
                "The server is offline or you are not connected to the internet or you didn't enter your Twitch name (REMEMBER TO CLICK APPLY).",
                "OK"
            )->show();
            updateButtonVisual();
            checkServer();

            return;
        }

        if (m_state == ConnectState::Verified){
            auto streamer = Mod::get()->getSettingValue<std::string>("streamer");

            auto req = web::WebRequest();
			req.header("authorization", SessionManager::sessionToken);
			req.postSync("http://79.72.19.222:3000/disconnect/" + streamer);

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

        auto streamer = Mod::get()->getSettingValue<std::string>("streamer");
        RuntimeState::activeStreamer = streamer;
        // the streamer name is stored in activeStreamer to prevent from changing the name after it's pending

        this->schedule(schedule_selector(ConnectButtonSettingNode::checkVerification), 1.0f);

        FLAlertLayer::create(
            "Connecting...",
            "Type -verify in your Twitch chat to connect the mod",
            "OK"
        )->show();

        std::string clientToken = Mod::get()->getSavedValue<std::string>("clientToken");
        web::WebRequest().header("client", clientToken).postSync("http://79.72.19.222:3000/connect/" + streamer);
    }

    ~ConnectButtonSettingNode() {
        // when closing the settings, stop polling and cancel pending
        this->unschedule(schedule_selector(ConnectButtonSettingNode::checkVerification));

        if (m_state == ConnectState::Pending) {
            m_state = ConnectState::Disconnected;
            auto streamer = Mod::get()->getSettingValue<std::string>("streamer");
			web::WebRequest().postSync("http://79.72.19.222:3000/cancel/" + streamer);
            RuntimeState::activeStreamer.clear();
        }
    }

    /*
        Connection states: 

        Disconnected - no active server connection
        Pending - waiting for streamer to type -verify in Twitch chat
        Verified - authenticated and connected
        Error - server offline or request failed
    */
    enum class ConnectState {
        Disconnected, Pending, Verified, Error
    };

    ConnectState m_state = ConnectState::Disconnected;

    void pollStatus() {
        auto streamer = Mod::get()->getSettingValue<std::string>("streamer");

        try {
            // check the connection status of the streamer
            std::string clientToken = Mod::get()->getSavedValue<std::string>("clientToken");
            auto res = web::WebRequest().header("client", clientToken).getSync("http://79.72.19.222:3000/status/" + streamer);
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
                this->unschedule(schedule_selector(ConnectButtonSettingNode::checkVerification));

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

        if (m_state == ConnectState::Pending || m_state == ConnectState::Verified){
            auto streamer = Mod::get()->getSettingValue<std::string>("streamer");

            // check for name change
            if (!RuntimeState::activeStreamer.empty() && streamer != RuntimeState::activeStreamer) {
                log::info("name changed");

                auto req = web::WebRequest();
                if (m_state == ConnectState::Pending){
                    req.postSync("http://79.72.19.222:3000/cancel/" + RuntimeState::activeStreamer);
                }
                if (m_state == ConnectState::Verified){
                    req.header("authorization", SessionManager::sessionToken);
                    req.postSync("http://79.72.19.222:3000/disconnect/" + RuntimeState::activeStreamer);
                }

                RuntimeState::connected = false;
                RuntimeState::activeStreamer.clear();

                m_state = ConnectState::Disconnected;
                log::info("disconnected");
                updateButtonVisual();
                this->unschedule(schedule_selector(ConnectButtonSettingNode::checkVerification));
            }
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
