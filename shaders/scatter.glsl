// Shared by the GLSL material and the C++ reflectance integration.
// Yarn coordinates: X across the float, Y along it, Z out of the cloth.
// Positions across and along are normalized to [-1/2,1/2].
const float PI = 3.14159265359f;

// With s=tan(u) the conic curvature can be written without conic anomaly
// angles. q>0: ellipse (1: circle), q=0: parabola, q<0: hyperbola.
float conicRadius(float u, float limit, float kappa, float diameter, float span) {
    float m = tan(limit);
    float b = 1.f + kappa * (1.f + 1.f/m);
    float q = b * abs(b);
    float extent = 0.5f * (span - diameter * sin(limit));
    float t = tan(u);
    float g = (1.f + t*t) / max(1.e-7f, 1.f + q*t*t);
    return extent * sqrt(max(0.f, 1.f + q*m*m)) / m * g * sqrt(g);
}

float phaseDensity(float cosine, float alpha, float beta) {
    // I0(beta) via convergent power series. Material range 0 <= beta <= 5.
    float z = beta * beta * 0.25f;
    float sum = 1.f;
    for (int i=12; i>0; --i) sum = 1.f + sum*z/float(i*i);
    return alpha + exp(-beta*cosine) / (2.f*PI*sum);
}

float band(float position, float center, float width, float footprint) {
    float bound = (1.f-width)*0.5f;
    float d = abs(position-clamp(center,-bound,bound));
    // Negative footprint integrates the normalized band for the CPU quadrature.
    if (footprint < 0.f) return 1.f;
    if (footprint == 0.f) return d < width*0.5f ? 1.f/width : 0.f;
    float a = min(d + footprint*0.5f, width*0.5f);
    float b = max(d - footprint*0.5f,-width*0.5f);
    return max(0.f,a-b)/(footprint*width);
}

float scattering(vec3 light, vec3 eye, float across, float along,
                 float diameter, float span, float limit, float kappa,
                 float psi, float alpha, float beta, float smoothing,
                 float width, float footprint) {
    if (min(light.z,eye.z) <= 0.f || kappa <= -1.f || limit <= 0.f ||
        span <= diameter*sin(limit) || smoothing < 0.f || smoothing >= 1.f) return 0.f;
    vec3 sumDir = light + eye;
    float distanceSum = length(sumDir);
    vec3 H = sumDir * (1.f/distanceSum);
    float u, v, radius, jacobian, density;
    if (psi == 0.f) {
        // Filament: solve the specular constraint for inclination.
        u = atan(H.y,H.z);
        if (abs(u) >= limit) return 0.f;
        density = band(along, u/(2.f*limit), width, footprint);
        if (density <= 0.f) return 0.f;
        v = across*PI;
        float knee = limit*(1.f-smoothing);
        radius = conicRadius(min(abs(u),knee),knee,kappa,diameter,span);
        if (smoothing > 0.f) density *= 1.f-smoothstep(knee,limit,abs(u));
        jacobian = PI/sqrt(H.y*H.y + H.z*H.z);
    } else {
        // Staple: project the half-vector into the normal section of
        // the spine. Solve for the azimuth of the reflecting fibers.
        u = 2.f*limit*along;
        float radial = H.z*cos(u) + H.y*sin(u);
        float axial = H.y*cos(u) - H.z*sin(u);
        float proj = sqrt(H.x*H.x + radial*radial);
        if (proj < 1.e-6f) return 0.f;
        float c = axial/(proj*tan(psi));
        if (abs(c) >= 1.f) return 0.f;
        v = acos(c) - atan(radial,H.x);
        if (abs(v) >= PI*0.5f) return 0.f;
        density = band(across, v/PI, width, footprint);
        if (density <= 0.f) return 0.f;
        radius = conicRadius(abs(u),limit,kappa,diameter,span);
        jacobian = 2.f*limit/(abs(sin(psi))*proj*sqrt(1.f-c*c));
    }
    vec3 m = vec3(sin(v),cos(v)*sin(u),cos(v)*cos(u));
    float i = dot(light,m), o = dot(eye,m);
    if (min(i,o) <= 0.f) return 0.f;
    float masking = i*o / (4.f*PI*(i+o));
    float r = 0.5f*diameter;
    float area = r*(radius + r*cos(v));
    return phaseDensity(dot(light,eye),alpha,beta) * masking * density
         * jacobian * area / distanceSum;
}
