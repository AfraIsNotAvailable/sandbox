#version 410 core

out vec4 FragColor;

in vec3 TexCoords;

uniform vec3 sunDir;       // Direction of the sun
uniform float timeOfDay;   // 0.0 to 24.0 (for stars mostly)

void main()
{
    vec3 viewDir = normalize(TexCoords);
    
    // --- Palette Definition ---
    vec3 dayTop     = vec3(0.2, 0.6, 1.0); // Nice Blue
    vec3 dayHorizon = vec3(0.7, 0.8, 1.0); // White-ish Blue
    
    vec3 sunsetTop     = vec3(0.2, 0.2, 0.4); // Purplish
    vec3 sunsetHorizon = vec3(0.8, 0.3, 0.1); // Orange
    
    vec3 nightTop     = vec3(0.0, 0.0, 0.1); // Dark Blue
    vec3 nightHorizon = vec3(0.0, 0.0, 0.2); // Slightly lighter
    
    // --- Calculate Sun Height (0 = Horizon, 1 = Zenith) ---
    float sunHeight = sunDir.y;
    
    // --- Background Gradient ---
    vec3 finalSky;
    float gradient = clamp(viewDir.y, 0.0, 1.0); // 0 at horizon, 1 at top
    
    if (sunHeight > 0.2) {
        // DAY
        finalSky = mix(dayHorizon, dayTop, gradient);
    } else if (sunHeight > -0.2) {
        // SUNSET / SUNRISE (Blend Day -> Sunset -> Night)
        float t = (sunHeight + 0.2) / 0.4; // Normalize to 0-1
        vec3 daySky = mix(dayHorizon, dayTop, gradient);
        vec3 setSky = mix(sunsetHorizon, sunsetTop, gradient);
        finalSky = mix(setSky, daySky, t);
    } else {
        // NIGHT
        finalSky = mix(nightHorizon, nightTop, gradient);
        
        // Simple procedural stars
        float stars = fract(sin(dot(viewDir.xyz, vec3(12.9898, 78.233, 45.5432))) * 43758.5453);
        if (stars > 0.995) finalSky += vec3(stars);
    }

    // --- Sun Disk ---
    float sunDot = dot(viewDir, normalize(sunDir));
    if (sunDot > 0.99) {
        finalSky = vec3(1.0, 0.9, 0.6); // Sun Color
    } else if (sunDot > 0.95) {
        // Sun Bloom
        finalSky += vec3(1.0, 0.6, 0.1) * (sunDot - 0.95) * 5.0;
    }

    FragColor = vec4(finalSky, 1.0);
}