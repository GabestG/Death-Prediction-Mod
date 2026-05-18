#include <Geode/Geode.hpp>

using namespace geode::prelude;

#include <Geode/modify/PlayLayer.hpp>
class $modify(MyPlayLayer, PlayLayer) {
	
	bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects){
		if (!PlayLayer::init(level, useReplay, dontCreateObjects)){
			return false;
		}
		log::info("Level started");

		return true;
	}

	void update(float dt){
		PlayLayer::update(dt);

		auto percent = m_decimalPercentage;
		log::info("Percent: {}", percent);
	}

	void destroyPlayer(PlayerObject* player, GameObject* object) {
		log::info("Player died!");

		PlayLayer::destroyPlayer(player, object);
	}
};