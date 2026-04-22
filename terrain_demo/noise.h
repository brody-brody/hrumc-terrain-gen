#pragma once

#include <glm/glm.hpp>
#include <cmath>
#include <random>

#pragma region Blending

// linearly interpolate from a to b by t, where t = 0 gives a and t = 1 gives b
inline float lerp(float a, float b, float t)
{
    return a + t * (b - a);
}

// smoothstep interpolation: unique quintic polynomial satisfying:
//   f(0) = 0,  f(1) = 1
//   f'(0) = 0, f'(1) = 0 (flat at both ends, no slope jump at cell borders)
//   f''(0) = 0, f''(1) = 0  (no curvature jump either)
inline float smoothstep(float t)
{
    // f(t) = 6t^5 - 15t^4 + 10t^3 
    return    6*t*t*t*t*t - 15*t*t*t*t + 10*t*t*t;
}

#pragma endregion

#pragma region Gradient Noise

// returns a random unit vector for the given grid corner
// pull a random number with the corner coordinates and the seed
// then draw a random angle from it
// the same inputs always produce the same vector (important)
inline glm::vec2 gradientAt(int ix, int iy, int seed)
{
    std::mt19937 rng(seed + ix * 1619 + iy * 31337);
    std::uniform_real_distribution<float> dist(0.0f, 2.0f * 3.14159265f);

    float angle = dist(rng);

    return { cosf(angle), sinf(angle) };
}

// one octave of Perlin-style gradient noise.
//
// for a point P inside a grid cell:
//   grab the gradient vector at each of the 4 corners
//   compute dot(gradient, P - corner) for each corner
//   blend the 4 results together using smoothstep or lerp
inline float perlinOctave(float x, float y, int seed, bool smooth)
{
    // which cell are we in and where
    int ix = (int)floorf(x);
    int iy = (int)floorf(y);
    float fx = x - ix;
    float fy = y - iy;

    // gradient vector at each corner of the cell
    glm::vec2 g_bottomLeft  = gradientAt(ix,   iy,   seed);
    glm::vec2 g_bottomRight = gradientAt(ix+1, iy,   seed);
    glm::vec2 g_topLeft     = gradientAt(ix,   iy+1, seed);
    glm::vec2 g_topRight    = gradientAt(ix+1, iy+1, seed);

    // dot(gradient, offset from corner to P), the core of the algorithm
    float n_bottomLeft = glm::dot(g_bottomLeft, {fx, fy});
    float n_bottomRight = glm::dot(g_bottomRight, {fx - 1.0f, fy});
    float n_topLeft = glm::dot(g_topLeft, {fx, fy - 1.0f});
    float n_topRight = glm::dot(g_topRight, {fx - 1.0f, fy - 1.0f});

    // blend weights across x and y
    // if smooth use smoothstep
    float u = smooth ? smoothstep(fx) : fx;
    float v = smooth ? smoothstep(fy) : fy;

    // interpolate bottom edge, top edge, and then the two values together to produce a height value
    float bottom = lerp(n_bottomLeft, n_bottomRight, u);
    float top = lerp(n_topLeft, n_topRight, u);

    return lerp(bottom, top, v);
}

#pragma endregion

#pragma region Fractal Brownian Motion

// adds up multiple octaves of noise
// each octave is doubling frequency and halving amplitude
// result is divided by the sum of amplitudes so  output stays in roughly [-1, 1]
inline float fbm(float x, float y, int seed, int octaves, bool smooth)
{
    float value = 0.0f;
    float amplitude = 1.0f;
    float frequency = 1.0f;
    float ampTotal = 0.0f;

    for (int k = 0; k < octaves; k++) 
    {
        value += amplitude * perlinOctave(x * frequency, y * frequency, seed + k * 3, smooth);
        ampTotal += amplitude;
        amplitude *= 0.5f;
        frequency *= 2.0f;
    }

    // normalize the final value to a roughly -1 to 1 range
    return value / ampTotal;
}

#pragma endregion

#pragma region White Noise

// every vertex gets a completely independent random value
// seed the random function with the vertex index
// get a random number in [-1, 1]
inline float pureRandom(int seed, int vertexIndex)
{
    std::mt19937 rng(seed + vertexIndex * 1619);
    std::uniform_real_distribution<float> dist(-1.0f, 1.0f);

    return dist(rng);
}

#pragma endregion