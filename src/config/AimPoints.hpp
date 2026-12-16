#pragma once

// Aimbot target points, shared by the Combat dropdown and the aim preview
// markers so the two always stay in sync.
namespace AimPoints
{
    enum Point : int
    {
        Head = 0,
        Neck,
        Chest,
        Center,
        Pelvis,
        LeftArm,
        RightArm,
        LeftHand,
        RightHand,
        LeftLeg,
        RightLeg,
        LeftFoot,
        RightFoot,
        Count
    };

    inline const char* Name(int point)
    {
        static const char* kNames[Count] = {
            "Head", "Neck", "Chest", "Center", "Pelvis",
            "Left Arm", "Right Arm", "Left Hand", "Right Hand",
            "Left Leg", "Right Leg", "Left Foot", "Right Foot",
        };
        return (point >= 0 && point < Count) ? kNames[point] : "?";
    }
}
