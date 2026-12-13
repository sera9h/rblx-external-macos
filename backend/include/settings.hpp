#pragma once

#include <string>
#include <vector>

namespace config {

struct Range {
    bool enabled{};
    int min{};
    int max{};
};

struct Values {
    struct {
        bool universal{};
        std::vector<std::string> players;
        std::vector<std::string> aimbot;
        std::vector<std::string> esp;
        std::vector<std::string> hitboxexpander;
    } whitelist;

    struct {
        bool enabled{};
        std::vector<int> toggle;
        std::string style{};
        bool stabilizer{};
        bool smoothing{};
        bool friendcheck{};
        bool allowLocalplayer{};
        bool allowLocalplayerTeam{};
        bool humanoids{};
        bool playerName{};
        bool healthLabel{};
        bool healthBar{};
        float distanceLimitMax{};
    } esp;

    struct {
        bool enabled{};
        std::vector<int> toggle;
        std::vector<int> trigger;
        bool alwaysOn{};
        std::string mode{};
        std::string part{};
        std::string closestTo{};
        bool lockOn{};
        float smoothness{}; // 0..100
        bool teamcheck{};
        bool friendcheck{};
        bool alivecheck{};
        bool wallcheck{};
        bool humanoids{};
    } aimbot;

    struct {
        bool enabled{};
        bool fill{};
        float fillTransparency{};
        float radius{};
        float thickness{};
        std::string color{};
    } fovcircle;

    struct {
        bool enabled{};
        bool buildings{};
        bool players{};
        bool playerGlow{};
        bool allowLocalplayerTeam{};
        bool setRoofOpacity{};
        bool humanoids{};
        float size{};
        float roofOpacity{};
    } radar;

    struct {
        bool enabled{};
        std::vector<int> toggle;
        bool teamcheck{};
        bool friendcheck{};
        bool alivecheck{};
        bool wallcheck{};
        int delay{};
        Range randomizedDelay{};
        Range randomizedReactionTime{};
        bool humanoids{};
    } triggerbot;

    struct {
        bool enabled{};
        std::vector<int> toggle;
        float speed{};
        float hover{};
        std::vector<int> forward, left, back, right, up, down;
    } fly;

    struct {
        bool enabled{};
        float speed{};
    } walkspeed;

    struct {
        bool enabled{};
        float value{};
    } jumppower;

    struct {
        bool enabled{};
        float value{};
    } jumpheight;

    struct {
        bool enabled{};
        bool value{};
    } usejumppower;

    struct {
        bool enabled{};
        float speed{};
    } velocityspeed;

    struct {
        bool enabled{};
        std::vector<int> toggle;
        float speed{};
    } freecam;

    struct {
        bool enabled{};
        std::vector<int> toggle;
    } infjump;

    struct {
        bool enabled{};
        std::vector<int> toggle;
        std::vector<int> trigger;
    } desync;

    struct {
        bool enabled{};
        std::vector<int> toggle;
        std::vector<int> trigger;
    } clicktp;

    struct {
        bool enabled{};
        float size{};
        bool friendcheck{};
        bool humanoids{};
        bool allowLocalplayer{};
        bool allowLocalplayerTeam{};
    } hitboxexpander;

    struct {
        bool enabled{};
        float value{};
    } gravity;

    struct {
        bool enabled{};
    } fullbright;

    struct {
        bool enabled{};
        float value{};
    } fov;

    struct {
        bool enabled{};
    } nofog;

    struct {
        bool enabled{};
    } unlockedcamerazoom;

    struct {
        bool enabled{};
        std::string username;
    } spectate;

    struct {
        bool enabled{};
        std::vector<int> toggle;
    } noclip;

    struct {
        bool enabled{};
        std::string style{};
        int colorIndex{};
        bool friendcheck{};
        bool humanoids{};
        bool allowLocalplayer{};
        bool allowLocalplayerTeam{};
    } chams;
};

}
