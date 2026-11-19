#pragma once

/* Every string the lab shows, in one place (an app keeps one copy header too).
 * No contractions; failures start with "Unable". */
namespace lab01_copy
{

constexpr const char *kCarouselTitle = "Who is it for?";
constexpr const char *kListTitle = "Notices";
constexpr const char *kMotionTitle = "Motion";
constexpr const char *kLayerTitle = "Faded card";
constexpr const char *kLayerBody = "This card fades as a whole, so LVGL draws it into a layer first.";
constexpr const char *kNoticeFormat = "Notice %d";
constexpr const char *kNoticeDetail = "Sent by Jordan, 2 minutes ago";
constexpr const char *kVariantFormat = "LVGL memory: %s";

constexpr const char *kNames[] = {"Maya", "Jordan", "Ana", "Sam", "Priya", "Leo", "Nora", "Eli"};

} /* namespace lab01_copy */
