#ifndef SIMULATOR_HPP
#define SIMULATOR_HPP

#include "Menu.hpp"
#include "Computer.hpp"
#include "Renderer.hpp"
#include "ComputeShader.hpp"
#include <mutex>
#include <thread>
#include <atomic>

/**
 * @brief A static class representing the simulation.
 */
class Simulator
{
public:

	static std::atomic<bool>	computation_done;	// True if the computation is done.
	static std::atomic<bool>	reload;				// True if the simulation have to restart.
	static std::atomic<bool>	waiting;			// True if the renderer is waiting.
	static std::atomic<bool>	vbo_resize_needed;	// True if particle count changed and VAO must be rebuilt.
	static SimulationType		simulation_type;	// The type of the simulation.
	static float				step;				// The time step of the simulation.
	static float				smoothing_length;	// The smoothing length of the gravitational force.
	static float				interaction_rate;	// The proportion of interactive stars.
	static int					nb_stars;			// The number of stars.
	static float				galaxy_diameter;	// The diameter of the galaxy.
	static float				galaxy_thickness;	// The thickness of the galaxy.
	static float				galaxies_distance;	// The distance between the galaxies.
	static float				stars_speed;		// The initial speed of the stars.
	static float				black_hole_mass;	// The mass of the black hole / central body.
	static float				collision_threshold;// Min distance to trigger a debris collision check.
	static int					fragmentation_count;// Number of fragments generated per collision.
	static float				time_scale;			// Simulation time acceleration factor.
	static float				planet_mass;		// Mass of the central body (debris mode).
	static float				orbit_min_radius;	// Inner orbit radius (debris mode).
	static float				orbit_max_radius;	// Outer orbit radius (debris mode).
	static int					total_collisions;	// Total collision count (debris mode).
	static float				simulation_time;	// Accumulated simulation time (debris mode).

	/**
	 * @brief Initialize the simulation.
	 */
	static void init();

	/**
	 * @brief Restart the simulation.
	 */
	static void restart();

	/**
	 * @brief Update the simulation settings from the menu.
	 */
	static void menu_update();

	/**
	 * @brief Compute the simulation.
	 */
	static void compute_update();

	/**
	 * @brief Render the simulation.
	 */
	static void render_update();

	/**
	 * @brief Check the simulation events.
	 *
	 * @param sf_event the SFML event object
	 */
	static void check_events(const sf::Event& sf_event);

	/**
	 * @brief Draw the simulation.
	 */
	static void draw();
};

#endif
