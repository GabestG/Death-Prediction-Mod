#include <Geode/Geode.hpp>
#include "RuntimeState.hpp"
#include "SessionManager.hpp"

using namespace geode::prelude;

#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/web.hpp>
#include <thread>

/*
	This is the code that handles the mod's startup checks and gameplay events.
	On launch it checks the server connection and restores the session if possible. 
	During a run it opens predictions, closes predictions, reports deaths and level completions.
	The server handles all Twitch interaction and point calculation. 
*/

class $modify(MyPlayLayer, PlayLayer) {
	
	struct Fields{
		int lastPercent = -1;
		bool hasDied = false;
		bool goTriggered = false;
		bool stopTriggered = false;
		int currentLevelID = 0;
		bool modActive = true;
	};

	bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects){
		if (!PlayLayer::init(level, useReplay, dontCreateObjects)){
			return false;
		}
		log::info("Level started");

		// on level start set everything to default and check if mod can be set active
		m_fields->lastPercent = -1;
		m_fields->goTriggered = false;
		m_fields->hasDied = false;
		m_fields->stopTriggered = false;

		m_fields->currentLevelID = level->m_levelID.value();
		int allowedID = Mod::get()->getSettingValue<int64_t>("allowed-level");

		m_fields->modActive = allowedID == 0 || m_fields->currentLevelID == allowedID;
		if (!Mod::get()->getSettingValue<bool>("state-switch")) m_fields->modActive = false;
		if (level->isPlatformer()) m_fields->modActive = false;

		return true;
	}

	void postUpdate(float dt){

		PlayLayer::postUpdate(dt);

		int percent = this->getCurrentPercentInt();

		if (this->m_isPracticeMode || this->m_startPosObject || !RuntimeState::serverOnline || !RuntimeState::connected || !m_fields->modActive){
			return;
		}

		auto& f = m_fields->lastPercent;

		// checking if the current percentage is bigger than the last to prevent from triggering "go" multiple times
		if (percent > f) {
			f = percent;
			auto goInt = Mod::get()->getSettingValue<int64_t>("far-value");
			auto stopInt = Mod::get()->getSettingValue<int64_t>("stop-value");
			std::string streamer = Mod::get()->getSettingValue<std::string>("streamer");

			if (stopInt < goInt) {
				stopInt = goInt + 1;
			}

			if (!m_fields->goTriggered && percent >= goInt){

				// notifying the server to open predictions and send the go message
				log::info("go");
				m_fields->goTriggered = true;
				std::string go = Mod::get()->getSettingValue<std::string>("go-message");
				std::string url = "http://79.72.19.222:3000/go/" + encodeURL(streamer) + "/" + encodeURL(go);

				std::thread([url](){
					auto req = web::WebRequest();
					req.header("authorization", SessionManager::sessionToken);
					req.postSync(url);
				}).detach();
			} 

			if (!m_fields->stopTriggered && percent >= stopInt){

				// notifying the server to stop predictions and send the stop message
				log::info("stop");
				m_fields->stopTriggered = true;
				std::string stop = Mod::get()->getSettingValue<std::string>("stop-message");
				if (!RuntimeState::serverOnline || !RuntimeState::connected) return;
				std::string url = "http://79.72.19.222:3000/stop/" + encodeURL(streamer) + "/" + encodeURL(stop);

				std::thread([url](){
					auto req = web::WebRequest();
					req.header("authorization", SessionManager::sessionToken);
					req.postSync(url);
				}).detach();
			}
		}
	}

	std::string encodeURL(const std::string& str){
		std::string encoded;
		// encoding the message so it can be sent to the server through the URL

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

		if (!this->m_isPracticeMode && this->m_startPosObject == nullptr && m_fields->modActive 
			&& RuntimeState::serverOnline && RuntimeState::connected){

			auto goInt = Mod::get()->getSettingValue<int64_t>("far-value");
			auto stopInt = Mod::get()->getSettingValue<int64_t>("stop-value");
			auto range = Mod::get()->getSettingValue<int64_t>("range-value");
			auto delay = Mod::get()->getSettingValue<double>("delay");
			auto tie = Mod::get()->getSettingValue<bool>("tie");
			auto earlyDeath = Mod::get()->getSettingValue<bool>("early-death");
			auto mult = Mod::get()->getSettingValue<int64_t>("multiplier");
			std::string streamer = Mod::get()->getSettingValue<std::string>("streamer");

			if (!m_fields->hasDied && percent >= goInt){

				auto stop = false;
				if (percent < stopInt && earlyDeath == true){
					// setting the stop to "true" stops the server from calculating the winner if the conditions are met
					stop = true;
				}

				// notifying the server about the death and sending the information it needs to calculate the winner and give points
				std::string url = "http://79.72.19.222:3000/death/" + encodeURL(streamer) + "/" + std::to_string(percent) + "/" 
				+ std::to_string(range) + "/" + std::to_string(delay) + "/" + std::to_string(tie) + "/" 
				+ std::to_string(mult) + "/" + std::to_string(stop);

				std::thread([url](){
					auto req = web::WebRequest();
					req.header("authorization", SessionManager::sessionToken);
					req.postSync(url);
				}).detach();
				m_fields->hasDied = true;
			}
		}

		PlayLayer::destroyPlayer(player, object);
	}

	void levelComplete() {

		if (!this->m_isPracticeMode && this->m_startPosObject == nullptr && m_fields->modActive 
			&& RuntimeState::serverOnline && RuntimeState::connected){

			auto delay = Mod::get()->getSettingValue<double>("delay");
			auto tie = Mod::get()->getSettingValue<bool>("tie");
			auto mult = Mod::get()->getSettingValue<int64_t>("multiplier");
			std::string streamer = Mod::get()->getSettingValue<std::string>("streamer");
			log::info("Player beat the level");

			// notifying the server that the level has been completed and sending the information it needs
			std::string url = "http://79.72.19.222:3000/complete/" + encodeURL(streamer) + "/" + std::to_string(delay) + "/" + 
			std::to_string(tie) + "/" + std::to_string(mult);

			std::thread([url](){
				auto req = web::WebRequest();
				req.header("authorization", SessionManager::sessionToken);
				req.postSync(url);
			}).detach();
		}		

		PlayLayer::levelComplete();
	}

	void resetLevel() {
		// on level reset set everything to default
		m_fields->lastPercent = -1;
		m_fields->goTriggered = false;
		m_fields->hasDied = false;
		m_fields->stopTriggered = false;

		PlayLayer::resetLevel();
	}
};

$on_mod(Loaded) {
	try {
		// checking if server is online on game launch
		auto ping = web::WebRequest().getSync("http://79.72.19.222:3000/ping");

		RuntimeState::serverOnline = ping.ok();

		if (!RuntimeState::serverOnline) {
			log::warn("Server offline");
			return;
		}
		log::info("Server online");

		// generate or load a persistent client token
		auto clientToken = Mod::get()->getSavedValue<std::string>("clientToken");

		if (clientToken.empty()){
			clientToken = std::to_string(std::rand()) + std::to_string(time(nullptr));
			Mod::get()->setSavedValue("clientToken", clientToken);
		}

		std::string streamer = Mod::get()->getSettingValue<std::string>("streamer");

		// checking streamer connection status
		auto res = web::WebRequest().header("client", clientToken).getSync("http://79.72.19.222:3000/status/" + streamer);

		auto jsonRes = res.json();
		if (!jsonRes) return;

		auto json = jsonRes.unwrap();

		auto stateRes = json["state"].asString();
		if (!stateRes) return;

		std::string state = stateRes.unwrap();

		if (state == "VERIFIED" || state == "ACTIVE") {
			// generating the session token for the session
			SessionManager::fetchSessionToken(streamer);
		}
	} catch (...) {
		RuntimeState::serverOnline = false;
		log::warn("Launch check failed");
	}
};