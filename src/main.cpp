#include <Geode/Geode.hpp>
#include "RuntimeState.hpp"
#include "SessionManager.hpp"

using namespace geode::prelude;

#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/web.hpp>

class $modify(MyPlayLayer, PlayLayer) {
	
	struct Fields{
		int lastPercent = -1;
		bool hasDied = false;
		bool goTriggered = false;
		bool stopTriggered = false;
	};

	bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects){
		if (!PlayLayer::init(level, useReplay, dontCreateObjects)){
			return false;
		}
		log::info("Level started");
		m_fields->lastPercent = -1;
		m_fields->goTriggered = false;
		m_fields->hasDied = false;
		m_fields->stopTriggered = false;

		return true;
	}

	void postUpdate(float dt){

		PlayLayer::postUpdate(dt);

		int percent = this->getCurrentPercentInt();

		if (this->m_isPracticeMode || this->m_startPosObject){
			return;
		}

		auto& f = m_fields->lastPercent;

		if (percent > f) {
			f = percent;
			auto goInt = Mod::get()->getSettingValue<int64_t>("far-value");
			auto stopInt = Mod::get()->getSettingValue<int64_t>("stop-value");
			std::string streamer = Mod::get()->getSettingValue<std::string>("streamer");

			if (stopInt < goInt) {
				stopInt = goInt + 1;
			}

			if (!m_fields->goTriggered && percent >= goInt && RuntimeState::serverOnline && RuntimeState::connected){
				log::info("go");
				m_fields->goTriggered = true;
				std::string go = Mod::get()->getSettingValue<std::string>("go-message");
				auto req = web::WebRequest();
				req.header("authorization", SessionManager::sessionToken);
				req.postSync("http://127.0.0.1:3000/go/" + encodeURL(streamer) + "/" + encodeURL(go));
			} 

			if (!m_fields->stopTriggered && percent >= stopInt && RuntimeState::serverOnline && RuntimeState::connected){
				log::info("stop");
				m_fields->stopTriggered = true;
				std::string stop = Mod::get()->getSettingValue<std::string>("stop-message");
				if (!RuntimeState::serverOnline || !RuntimeState::connected) return;
				auto req = web::WebRequest();
				req.header("authorization", SessionManager::sessionToken);
				req.postSync("http://127.0.0.1:3000/stop/" + encodeURL(streamer) + "/" + encodeURL(stop));
			}
		}
	}

	std::string encodeURL(const std::string& str){
		std::string encoded;

		for (char c : str)
		{
			if (c == ' ') encoded += "%20";
			else if (c == '#') encoded += "%23";
			else if (c == '?') encoded += "%3F";
			else if (c == '&') encoded += "%26";
			else if (c == '/') encoded += "%2F";
			else encoded += c;
		}
		return encoded;
	}

	void destroyPlayer(PlayerObject* player, GameObject* object) {

		int percent = this->getCurrentPercentInt();

		if (!this->m_isPracticeMode && this->m_startPosObject == nullptr){

			auto goInt = Mod::get()->getSettingValue<int64_t>("far-value");
			auto range = Mod::get()->getSettingValue<int64_t>("range-value");
			auto delay = Mod::get()->getSettingValue<double>("delay");
			std::string streamer = Mod::get()->getSettingValue<std::string>("streamer");

			if (!m_fields->hasDied && percent >= goInt && RuntimeState::serverOnline && RuntimeState::connected){
				auto req = web::WebRequest();
				req.header("authorization", SessionManager::sessionToken);
				req.postSync("http://127.0.0.1:3000/death/" + encodeURL(streamer) + "/" + std::to_string(percent) + "/" + std::to_string(range) + "/" + std::to_string(delay));
				m_fields->hasDied = true;
			}
		}

		PlayLayer::destroyPlayer(player, object);
	}

	void levelComplete() {

		if (!this->m_isPracticeMode && this->m_startPosObject == nullptr && RuntimeState::serverOnline && RuntimeState::connected){

			auto delay = Mod::get()->getSettingValue<double>("delay");
			std::string streamer = Mod::get()->getSettingValue<std::string>("streamer");

			log::info("Player beat he level");
			auto req = web::WebRequest();
			req.header("authorization", SessionManager::sessionToken);
			req.postSync("http://127.0.0.1:3000/complete/" + encodeURL(streamer) + "/" + std::to_string(delay));
		}		

		PlayLayer::levelComplete();
	}

	void resetLevel() {
		m_fields->lastPercent = -1;
		m_fields->goTriggered = false;
		m_fields->hasDied = false;
		m_fields->stopTriggered = false;

		PlayLayer::resetLevel();
	}
};

$on_mod(Loaded) {
	try {
		auto ping = web::WebRequest().getSync("http://127.0.0.1:3000/ping");

		RuntimeState::serverOnline = ping.ok();

		if (!RuntimeState::serverOnline) {
			log::warn("Server offline");
			return;
		}
		log::info("Server online");

		std::string streamer = Mod::get()->getSettingValue<std::string>("streamer");

		auto res = web::WebRequest().getSync("http://127.0.0.1:3000/status/" + streamer);

		auto json = res.json().unwrap();
		std::string state = json["state"].asString().unwrap();

		if (state == "VERIFIED" || state == "ACTIVE") {
			SessionManager::fetchSessionToken(streamer);
		}
	} catch (...) {
		RuntimeState::serverOnline = false;
		log::warn("Launch check failed");
	}
}