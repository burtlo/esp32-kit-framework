#pragma once

/* Every string the lab shows, in one place. No contractions; failures start with "Unable". */
namespace link_copy
{

constexpr const char *kTitle = "Board link";
constexpr const char *kJoiningWifi = "Joining Wi-Fi";
constexpr const char *kNoWifi = "Unable to join Wi-Fi";
constexpr const char *kNoLink = "Unable to start the link";
constexpr const char *kConnecting = "Joining the relay";
constexpr const char *kUp = "Linked";
constexpr const char *kDown = "Link lost, trying again";
constexpr const char *kRoomOneFormat = "Room %s, 1 page";
constexpr const char *kRoomFormat = "Room %s, %d pages";
constexpr const char *kNoRoom = "";
constexpr const char *kCountsFormat = "In %u, out %u, dropped %u";
constexpr const char *kNoMessage = "No messages yet";

} /* namespace link_copy */
