#pragma once

namespace camcursor
{

// ---- Output vector layout (index = position inside the palm / hand result vectors) ----
// Both start with the box: [x1, y1, x2, y2], then landmarks.
inline constexpr size_t BOX_X1 = 0;
inline constexpr size_t BOX_Y1 = 1;
inline constexpr size_t BOX_X2 = 2;
inline constexpr size_t BOX_Y2 = 3;
inline constexpr size_t LANDMARKS_START = 4;

// Palm: box, 7 landmarks (x, y), score.
inline constexpr size_t PALM_LANDMARK_STRIDE = 2;
inline constexpr size_t PALM_SCORE_IDX       = 18;
inline constexpr size_t PALM_VEC_SIZE        = 19;

// Hand: box, 21 screen landmarks (x, y, z), 21 world landmarks, handedness, score.
inline constexpr size_t HAND_LANDMARK_STRIDE = 3;
inline constexpr size_t HAND_HANDEDNESS_IDX  = 130;
inline constexpr size_t HAND_SCORE_IDX       = 131;
inline constexpr size_t HAND_VEC_SIZE        = 132;

// Palm to hand translation vector. Palm joint i is at hand[IDS[i]] (<- without stride math for simplicity)
inline constexpr size_t PALM_TO_HAND_JOINT_IDS[] {0, 5, 9, 13, 17, 1, 2};

// ---- Landmark ids (which joint, not where it sits in the vector) ----
inline constexpr size_t MAX_PALM_JOINTS = 7;
inline constexpr size_t MAX_HAND_JOINTS = 21;

inline constexpr int WRIST        = 0;
inline constexpr int THUMB_JOINT2 = 2;
inline constexpr int THUMB_JOINT3 = 3;
inline constexpr int THUMB_TIP    = 4;
inline constexpr int INDEX_BASE   = 5;
inline constexpr int INDEX_JOINT3 = 7;
inline constexpr int INDEX_TIP    = 8;
inline constexpr int MIDDL_BASE   = 9;
inline constexpr int MIDDL_JOINT3 = 11;
inline constexpr int MIDDL_TIP    = 12;
inline constexpr int RING_BASE    = 13;
inline constexpr int RING_TIP     = 16;
inline constexpr int PINKY_BASE   = 17;
inline constexpr int PINKY_TIP    = 20;

// Palm landmark indices (PalmDetector order) used to find the hand's rotation.
inline constexpr size_t PALM_BASE = 0;
inline constexpr size_t MIDDLE_FINGER_BASE = 2;
inline constexpr size_t RING_FINGER_BASE = 3;

} // namespace camcursor
