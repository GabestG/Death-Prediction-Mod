#include <Geode/Geode.hpp>

using namespace geode::prelude;

#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/web.hpp>

class $modify(MyPlayLayer, PlayLayer) {
	
	struct Fields{
		int lastPercent = -1;
		bool hasDied = false;
		bool goTriggered = false;
	};

	bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects){
		if (!PlayLayer::init(level, useReplay, dontCreateObjects)){
			return false;
		}
		log::info("Level started");
		m_fields->lastPercent = -1;
		m_fields->goTriggered = false;
		m_fields->hasDied = false;

		return true;
	}

	void postUpdate(float dt){
		PlayLayer::postUpdate(dt);

		auto& f = m_fields->lastPercent;

		int percent = this->getCurrentPercentInt();
		if (percent > f) {
			f = percent;
			log::info("Percent: {}", percent);
			auto goInt = Mod::get()->getSettingValue<int64_t>("far-value");
			if (!m_fields->goTriggered && percent >= goInt){
				log::info("go");
				m_fields->goTriggered = true;
				auto req = web::WebRequest();
				auto future = req.post("http://127.0.0.1:3000/event");
			} 
		}
	}

	void destroyPlayer(PlayerObject* player, GameObject* object) {
		int percent = this->getCurrentPercentInt();
		auto goInt = Mod::get()->getSettingValue<int64_t>("far-value");

		if (!m_fields->hasDied && percent >= goInt && percent < 100){
			log::info("Player died at {}", percent);
			m_fields->hasDied = true;
		}

		PlayLayer::destroyPlayer(player, object);
	}

	void resetLevel() {
		m_fields->lastPercent = -1;
		m_fields->goTriggered = false;
		m_fields->hasDied = false;

		PlayLayer::resetLevel();
	}
};