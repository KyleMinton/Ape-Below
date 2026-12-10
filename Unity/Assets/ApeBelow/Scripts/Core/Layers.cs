namespace ApeBelow
{
    /// <summary>Physics/render layers the project setup creates (Ape Below > Setup > Project Settings).</summary>
    public static class Layers
    {
        public const int Player = 8;     // the player's body parts and query shapes
        public const int Hollow = 9;     // the monster
        public const int Pickup = 10;    // glowstones
        public const int LocalHead = 11; // the local player's own head model (hidden from their camera)

        /// <summary>World geometry: what arms push on and what blocks the Hollow's sight.</summary>
        public const int WorldMask = ~((1 << Player) | (1 << Hollow) | (1 << Pickup) | (1 << LocalHead) | (1 << 2));
    }
}
