#include "Computer.hpp"
#include "Simulator.hpp"
#include <cmath>
#include <algorithm>

std::vector<dim::Vector4>	Computer::positions;
std::vector<dim::Vector4>	Computer::speeds;
std::vector<dim::Vector4>	Computer::accelerations;
std::vector<float>			Computer::debris_generations;
cl::Buffer					Computer::positions_buffer;
cl::Buffer					Computer::speeds_buffer;
cl::Buffer					Computer::accelerations_buffer;
cl::Buffer					Computer::step_buffer;
cl::Buffer					Computer::smoothing_length_buffer;
cl::Buffer					Computer::interaction_rate_buffer;
cl::Buffer					Computer::black_hole_mass_buffer;

dim::Vector3 Computer::random_sphere()
{
	dim::Vector3 result = dim::Vector3::null;

	do
	{
		result.x = dim::random_float(-Simulator::galaxy_diameter / 2.f, Simulator::galaxy_diameter / 2.f);
		result.y = dim::random_float(-Simulator::galaxy_diameter / 2.f, Simulator::galaxy_diameter / 2.f);
		result.z = dim::random_float(-Simulator::galaxy_diameter / 2.f, Simulator::galaxy_diameter / 2.f);
	}
	while (result.get_norm() > Simulator::galaxy_diameter / 2.f);

	return result;
}

void Computer::create_galaxy(int i)
{
	positions[i].set_norm(static_cast<float>(pow(positions[i].get_norm() / (Simulator::galaxy_diameter / 2.f), 5)) * (Simulator::galaxy_diameter / 2.f));
	positions[i].y *= Simulator::galaxy_thickness / Simulator::galaxy_diameter;
	speeds[i] = dim::Vector4(dim::normalize(dim::Vector3(positions[i]) ^ dim::Vector3(0.f, 1.f, 0.f)) * Simulator::stars_speed, 0.f);
}

void Computer::create_collision(int i)
{
	create_galaxy(i);

	if (i % 2)
		positions[i].x -= Simulator::galaxies_distance / 2.f;

	else
	{
		positions[i].x += Simulator::galaxies_distance / 2.f;
		std::swap(positions[i].y, positions[i].z);
		std::swap(speeds[i].y, speeds[i].z);
	}

}

void Computer::create_universe(int i)
{
	speeds[i] = positions[i];
	speeds[i].set_norm((speeds[i].get_norm() / (Simulator::galaxy_diameter / 2.f)) * Simulator::stars_speed);
}

void Computer::create_debris(int i)
{
	// Rejection-sample a random unit direction
	dim::Vector3 dir;
	do
	{
		dir.x = dim::random_float(-1.f, 1.f);
		dir.y = dim::random_float(-1.f, 1.f);
		dir.z = dim::random_float(-1.f, 1.f);
	}
	while (dir.get_norm() > 1.f || dir.get_norm() < 0.001f);
	dir = dim::normalize(dir);

	// Place at random radius in the debris belt
	float r = dim::random_float(Simulator::orbit_min_radius, Simulator::orbit_max_radius);
	dim::Vector3 pos = dir * r;
	positions[i] = dim::Vector4(pos, 0.f);

	// Circular orbit velocity: v = sqrt(GM / r)
	float v_circ = std::sqrt(Simulator::planet_mass / r);

	// Orbital tangent perpendicular to radial direction
	dim::Vector3 up = (std::abs(dir.y) < 0.9f) ? dim::Vector3(0.f, 1.f, 0.f) : dim::Vector3(1.f, 0.f, 0.f);
	dim::Vector3 tangent = dim::normalize(pos ^ up);

	// Small perturbation to create slightly elliptical orbits
	float perturbation = dim::random_float(0.9f, 1.1f);
	speeds[i] = dim::Vector4(tangent * v_circ * perturbation, 0.f);
}

void Computer::init()
{
	positions.clear();
	speeds.clear();
	accelerations.clear();
	debris_generations.clear();

	positions.resize(Simulator::nb_stars);
	speeds.resize(Simulator::nb_stars);
	accelerations.resize(Simulator::nb_stars, dim::Vector4::null);

	if (Simulator::simulation_type == SimulationType::Debris)
		debris_generations.assign(Simulator::nb_stars, 0.f);

	for (int i = 0; i < Simulator::nb_stars; i++)
	{
		positions[i] = dim::Vector4(random_sphere(), 0.f);

		switch (Simulator::simulation_type)
		{
		case SimulationType::Galaxy:    create_galaxy(i);    break;
		case SimulationType::Collision: create_collision(i); break;
		case SimulationType::Universe:  create_universe(i);  break;
		case SimulationType::Debris:    create_debris(i);    break;
		default: break;
		}
	}

	positions_buffer = ComputeShader::Buffer(positions, Permissions::All);
	speeds_buffer = ComputeShader::Buffer(speeds, Permissions::All);
	accelerations_buffer = ComputeShader::Buffer(accelerations, Permissions::All);
	step_buffer = ComputeShader::Buffer(Simulator::step, Permissions::Read);
	smoothing_length_buffer = ComputeShader::Buffer(Simulator::smoothing_length, Permissions::Read);
	interaction_rate_buffer = ComputeShader::Buffer(Simulator::interaction_rate, Permissions::Read);
	black_hole_mass_buffer = ComputeShader::Buffer(Simulator::black_hole_mass, Permissions::Read);
}

void Computer::compute()
{
	step_buffer = ComputeShader::Buffer(Simulator::step, Permissions::Read);
	smoothing_length_buffer = ComputeShader::Buffer(Simulator::smoothing_length, Permissions::Read);
	interaction_rate_buffer = ComputeShader::Buffer(Simulator::interaction_rate, Permissions::Read);
	black_hole_mass_buffer = ComputeShader::Buffer(Simulator::black_hole_mass, Permissions::Read);

	// The interactions computations.
	ComputeShader::launch("interactions", { &positions_buffer, &accelerations_buffer, &interaction_rate_buffer,
		&smoothing_length_buffer, &black_hole_mass_buffer }, cl::NDRange(accelerations.size()));
	ComputeShader::get_data(accelerations_buffer, accelerations);

	// The integration computation.
	ComputeShader::launch("integration", { &positions_buffer, &speeds_buffer, &accelerations_buffer, &step_buffer }, cl::NDRange(speeds.size()));
	ComputeShader::get_data(positions_buffer, positions);
	ComputeShader::get_data(speeds_buffer, speeds);

	if (Simulator::simulation_type != SimulationType::Debris)
		return;

	// Accumulate simulation time
	Simulator::simulation_time += Simulator::step * Simulator::time_scale;

	// Sync debris generation into speeds.w immediately after GPU readback.
	// The integration kernel uses float3 and doesn't modify .w, but re-encoding
	// here is explicit and correct regardless of GPU behavior.
	int n = static_cast<int>(positions.size());
	for (int i = 0; i < n; i++)
		speeds[i].w = debris_generations[i];

	// --- CPU-side probabilistic collision detection ---
	// Cap to avoid runaway Kessler cascade overwhelming performance
	static const int max_debris = 5000;
	float threshold_sq = Simulator::collision_threshold * Simulator::collision_threshold;
	// Cross-section for Poisson probability: sigma = threshold^2
	float sigma = threshold_sq;

	std::vector<bool> collided(n, false);
	std::vector<dim::Vector4> new_positions;
	std::vector<dim::Vector4> new_speeds;
	std::vector<float> new_generations;

	for (int i = 0; i < n - 1; i++)
	{
		if (collided[i])
			continue;

		for (int j = i + 1; j < n; j++)
		{
			if (collided[j])
				continue;

			dim::Vector3 pi(positions[i].x, positions[i].y, positions[i].z);
			dim::Vector3 pj(positions[j].x, positions[j].y, positions[j].z);
			dim::Vector3 delta = pj - pi;
			float dist_sq = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;

			if (dist_sq >= threshold_sq)
				continue;

			dim::Vector3 vi(speeds[i].x, speeds[i].y, speeds[i].z);
			dim::Vector3 vj(speeds[j].x, speeds[j].y, speeds[j].z);
			dim::Vector3 v_rel = vj - vi;
			float v_rel_mag = std::sqrt(v_rel.x * v_rel.x + v_rel.y * v_rel.y + v_rel.z * v_rel.z);

			// Poisson collision probability: P = 1 - exp(-sigma * v_rel * dt)
			float prob = 1.f - std::exp(-sigma * v_rel_mag * Simulator::step);
			if (dim::random_float(0.f, 1.f) >= prob)
				continue;

			// Collision confirmed
			collided[i] = true;
			collided[j] = true;
			Simulator::total_collisions++;

			// Only spawn fragments if below the debris cap
			if (n + static_cast<int>(new_positions.size()) < max_debris)
			{
				float next_gen = std::min(std::max(debris_generations[i], debris_generations[j]) + 1.f, 5.f);
				dim::Vector3 center = (pi + pj) * 0.5f;
				dim::Vector3 momentum = (vi + vj) * 0.5f;

				for (int f = 0; f < Simulator::fragmentation_count; f++)
				{
					dim::Vector3 scatter;
					do
					{
						scatter.x = dim::random_float(-1.f, 1.f);
						scatter.y = dim::random_float(-1.f, 1.f);
						scatter.z = dim::random_float(-1.f, 1.f);
					}
					while (scatter.get_norm() > 1.f || scatter.get_norm() < 0.001f);
					scatter = dim::normalize(scatter) * (v_rel_mag * 0.3f);

					new_positions.push_back(dim::Vector4(center + scatter * 0.05f, 0.f));
					new_speeds.push_back(dim::Vector4(momentum + scatter, next_gen)); // w = generation
					new_generations.push_back(next_gen);
				}
			}
			break; // each particle collides at most once per step
		}
	}

	if (new_positions.empty() && std::none_of(collided.begin(), collided.end(), [](bool b){ return b; }))
		return;

	// Rebuild particle arrays: keep survivors, append fragments
	std::vector<dim::Vector4> next_pos, next_spd;
	std::vector<float> next_gen;
	next_pos.reserve(n + static_cast<int>(new_positions.size()));
	next_spd.reserve(n + static_cast<int>(new_speeds.size()));
	next_gen.reserve(n + static_cast<int>(new_generations.size()));

	for (int i = 0; i < n; i++)
	{
		if (!collided[i])
		{
			next_pos.push_back(positions[i]);
			next_spd.push_back(speeds[i]);
			next_gen.push_back(debris_generations[i]);
		}
	}
	next_pos.insert(next_pos.end(), new_positions.begin(), new_positions.end());
	next_spd.insert(next_spd.end(), new_speeds.begin(), new_speeds.end());
	next_gen.insert(next_gen.end(), new_generations.begin(), new_generations.end());

	positions = std::move(next_pos);
	speeds = std::move(next_spd);
	accelerations.assign(positions.size(), dim::Vector4::null);
	debris_generations = std::move(next_gen);

	// Reinit GPU buffers for new particle count (speeds already have w=generation encoded)
	positions_buffer = ComputeShader::Buffer(positions, Permissions::All);
	speeds_buffer = ComputeShader::Buffer(speeds, Permissions::All);
	accelerations_buffer = ComputeShader::Buffer(accelerations, Permissions::All);
	Simulator::vbo_resize_needed = true;
}
