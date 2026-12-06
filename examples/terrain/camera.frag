// Buffer B: the camera's height, a single pixel that remembers its value between frames.
// Its size (1x1) is set by the @bufferB line in image.frag.
//
//   .r  camera height
//   .g  the height it is heading for (for debugging)
//
// A height worked out fresh each frame from the ground ahead jumps whenever a peak
// comes into view. Instead each frame moves part of the way from last frame's height
// towards that target: quickly when climbing, so it clears the peak, and slowly when
// descending, so it glides down afterwards.
// Run with: ./stclone examples/terrain/image.frag
//
// @iChannel0 = A wrap=repeat
// @iChannel1 = B

#define CRUISE_HEIGHT 0.55      // fraction of HEIGHT_SCALE to fly at over low ground
#define CLEARANCE     1.5       // height to keep above the ground ahead
#define LOOK_AHEAD    12.0      // how far ahead to check the ground
#define CLIMB_RATE    2.5       // per second; higher follows the target more tightly
#define DESCEND_RATE  0.6

// The height the camera should be at, from the highest ground along the path ahead
float target_height(float time)
{
    vec2  xz     = camera_xz(time);
    float ground = 0.0;
    for(int i = 0; i <= 8; ++i)
        ground = max(ground, terrain(xz + LOOK_AHEAD * float(i) / 8.0 * CAM_HEADING));

    return max(ground + CLEARANCE, CRUISE_HEIGHT * HEIGHT_SCALE);
}

void mainImage(out vec4 fragColor, in vec2 fragCoord)
{
    float target = target_height(iTime);

    // first frame (or after r): start at the target
    if(iFrame == 0)
    {
        fragColor = vec4(target, target, 0.0, 1.0);
        return;
    }

    float height = texelFetch(iChannel1, ivec2(0), 0).r;

    // Exponential easing: move a fraction of the remaining distance. Basing the fraction
    // on iTimeDelta keeps the motion the same speed at any frame rate.
    float rate = (target > height) ? CLIMB_RATE : DESCEND_RATE;
    height = mix(height, target, 1.0 - exp(-rate * iTimeDelta));

    // never below the ground directly underneath, however fast that rises
    height = max(height, terrain(camera_xz(iTime)) + 0.5);

    fragColor = vec4(height, target, 0.0, 1.0);
}
