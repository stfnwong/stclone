#define PI 3.14159265359
#define VIEW_START 1.6
#define VIEW_END 4.4


// Use a noise texture 
// @iChannel0 = tex/noise256.png

int CAM_RAY_STEPS = 64;
int SHAD_RAY_STEPS = 16;
float MAX_TRANSP = 0.7;
float EXPOSURE = 10.0;

// Camera 
vec3 cam_dir = normalize(vec3(-1, 0.0, 0.0));
vec3 cam_pos = vec3(1.2, 0.0, 0.0);
float focal_len = 1.1;
//float focal_len = 1.0;

// Light 
vec3 light_color = vec3(0.4, 0.72, 0.25);
//vec3 light_color = vec3(0.75);
vec3 light_pos = vec3(1.0);

// Dust
float density = 5.0;    // higher = more sparse?
float anisotropy = 0.25;
vec3 vol_col = vec3(0.7, 0.22, 0.3);
//vec3 vol_col = vec3(0.1, 0.15, 0.21);

float power = 1.1;


vec3 pow_v(vec3 v, float p) { 
	return vec3(pow(v.x, p), pow(v.y, p), pow(v.z, p));
}

float max_v(vec3 v) { 
	return max(max(v.x, v.y), v.z);
}

bool inside_shape(vec3 pos) {
	vec3 z = pos;
	float r;
	float zr;
	float sin_theta;
	float phi;
	float theta;

	for(int i = 0; i < 4; i++) {
		r = length(z);
		if(r > 1.25)
			break;
		theta = acos(z.z / r) * power;
		phi = atan(z.y, z.x) * power;
		sin_theta = sin(theta);
		z = pow(r, power) * vec3(sin_theta * vec2(cos(phi), sin(phi)), cos(theta)) + pos;
	}

	//return r < 1.0 && r > 0.45;
	return r < 1.0 && r > 0.25;
}

// Henyey-Greenstein analytical phase function for approximating scattering (eg: due to dust)
// https://www.oceanopticsbook.info/view/scattering/level-2/the-henyey-greenstein-phase-function
float henyey_greenstein(vec3 pos, vec3 dir) {
	float cos_theta = dot(dir, normalize(light_pos - pos));
	return PI / 4.0 * (1.0 - anisotropy * anisotropy) / pow(1.0 + anisotropy * anisotropy - 2.0 * anisotropy * cos_theta, 3.0/2.0);
}

vec3 light_recv(vec3 pos, float head_start) {
	float light_dist = length(light_pos - pos);
	vec3 light_dir = normalize(light_pos - pos);
	float step_size = light_dist / float(SHAD_RAY_STEPS);
	vec3 absoprtion = vec3(1.0);

	pos += head_start * light_dir * step_size;

	for(int i = 0; i < SHAD_RAY_STEPS; ++i) {
		if(inside_shape(pos))
			absoprtion *= pow_v(vec3(1) - vol_col, step_size * density);
		pos += light_dir * step_size;
	}

	return absoprtion * light_color / (light_dist * light_dist);
}


vec3 rotate_z(vec3 p, float angle) {
	return vec3(
		cos(angle) * p.x + sin(angle) * p.y,
	   -sin(angle) * p.x + cos(angle) * p.y,
	   p.z
   );

}

void mainImage(out vec4 fragColor, in vec2 fragCoord) {
	cam_dir = rotate_z(cam_dir, -iTime / 1.0);
	cam_pos = rotate_z(cam_pos, -iTime / 1.0);
	power = abs(cos(iTime/5.0)) * 2.0 + 2.2;
	//power = abs(cos(iTime/5.0)) * 2.0 + 1.0;

	//light_pos = vec3(cos(iTime / 1.0), -sin(iTime / 1.0), cos(iTime / 1.0)) * 1.75;
	light_pos = vec3(cos(iTime / 2.0), -sin(iTime / 2.0), cos(iTime / 1.0)) * 1.5;

	vec2 uv = (fragCoord.xy - iResolution.xy / 2.0) / iResolution.y;

	vec3 cam_x = vec3(-cam_dir.y, cam_dir.x, 0);
	vec3 cam_y = cross(cam_x, cam_dir);
	vec3 sensor_x = cam_x * (uv.x / length(cam_x));
	vec3 sensor_y = cam_y * (uv.y / length(cam_y));
	vec3 center_sensor = cam_pos - cam_dir * focal_len;
	vec3 pos_on_sensor = center_sensor + sensor_x + sensor_y;
	vec3 dir = normalize(cam_pos - pos_on_sensor);

	vec3 pos = cam_pos + dir * VIEW_START;
	float hg = henyey_greenstein(pos, dir);
	vec3 color = vec3(0.0);

	float step_size = (VIEW_END - VIEW_START) / float(CAM_RAY_STEPS);
	vec3 absorption = vec3(1.0);

	float head_start = texture(iChannel0, fragCoord / vec2(1024)).a;

	pos += head_start * dir * step_size;

	for(int i = 0; i < CAM_RAY_STEPS; ++i) { 
		if(length(light_pos - pos) < 0.05) {
			color += 18.0 * absorption * light_color;
			break;
		}

		if(inside_shape(pos)) {
			color += vol_col * absorption * light_recv(pos, head_start) * hg * step_size * density;
			absorption *= pow_v(vec3(1.0) - vol_col, step_size * density);
		}

		pos += dir * step_size;
		if(max_v(absorption) < 1.0 - MAX_TRANSP)
			break;
	}

	fragColor = vec4(log(EXPOSURE * color + vec3(1.0)), 1.0);  // log reduce clipping and desaturates
}

