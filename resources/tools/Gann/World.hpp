/*
 * Flappy birds simulation and training using Gann neural networks.
 *
 * Copyright (c) 2026 Mira
 *
 * This software is provided 'as-is', without any express or implied warranty.
 * In no event will the authors be held liable for any damages arising from
 * the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 *    claim that you wrote the original software.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

/* Paramètres physiques et dimensions du monde Flappy, exprimés en pixels et secondes. */
struct Config {
    /* Largeur du monde en pixels. */
    double world_width{800.0};
    /* Hauteur du monde en pixels. */
    double world_height{600.0};

    /* Abscisse fixe des oiseaux en pixels. */
    double bird_x{160.0};
    /* Rayon de collision et de dessin des oiseaux en pixels. */
    double bird_radius{16.0};

    /* Accélération gravitationnelle en pixels par seconde carrée. */
    double gravity{1200.0};
    /* Vitesse verticale appliquée lors d'un saut, négative vers le haut, en pixels par seconde. */
    double jump_velocity{-380.0};
    /* Vitesse maximale de chute en pixels par seconde. */
    double max_fall_speed{600.0};

    /* Vitesse horizontale des tuyaux en pixels par seconde. */
    double pipe_speed{220.0};
    /* Largeur d'un tuyau en pixels. */
    double pipe_width{70.0};
    /* Hauteur verticale de l'ouverture entre les tuyaux en pixels. */
    double pipe_gap{160.0};
    /* Distance horizontale entre les tuyaux en pixels. */
    double pipe_spacing{320.0};

    /* Durée fixe d'un pas de simulation en secondes ; la valeur par défaut correspond à 60 Hz. */
    double fixed_dt{1.0 / 60.0};
};

/* Tuyau mobile composé d'une ouverture centrée sur gap_y. */
struct Pipe {
    /* Abscisse du bord gauche du tuyau en pixels. */
    double x{0.0};
    /* Ordonnée du centre de l'ouverture en pixels. */
    double gap_y{0.0};
    /* Indique si le tuyau a déjà été franchi par le groupe d'oiseaux de ce monde. */
    bool passed{false};
};

/* État physique, progression et score d'un oiseau. */
struct Bird {
    /* Position verticale du centre de l'oiseau en pixels, croissante vers le bas. */
    double y{0.0};
    /* Vitesse verticale en pixels par seconde, positive vers le bas. */
    double vy{0.0};
    /* Indique si l'oiseau n'a pas encore subi de collision. */
    bool alive{true};
    /* Nombre de tuyaux franchis pendant la manche courante. */
    std::size_t pipes_passed{0};
    /* Nombre de pas de simulation vécus pendant la manche courante. */
    std::size_t ticks_alive{0};

    /* Calcule la fitness évolutive : un point par pas vécu et 500 par tuyau franchi. */
    double fitness() const noexcept {
        return static_cast<double>(ticks_alive) + static_cast<double>(pipes_passed) * 500.0;
    }
};

/* Simulation physique indépendante du rendu et pilotant un groupe d'oiseaux. */
class World {
public:
    /*
     * Crée un monde contenant bird_count oiseaux et initialise les tuyaux.
     * La même graine et les mêmes paramètres produisent le même parcours sur
     * une même implémentation de la bibliothèque standard.
     *
     * cfg doit décrire un monde valide : dimensions et pas de temps positifs,
     * pipe_spacing et pipe_gap positifs, et world_height >= pipe_gap + 120.
     */
    explicit World(std::size_t bird_count, std::uint64_t seed = 42, const Config& cfg = {});

    /* Réinitialise oiseaux, tuyaux et compteur de pas avec le parcours de seed. */
    void reset(std::uint64_t seed);

    /*
     * Applique une action par oiseau et avance le monde d'un pas fixe.
     * jump_actions[i] == true déclenche un saut pour l'oiseau i encore vivant.
     * La taille de jump_actions doit être égale au nombre d'oiseaux ; cette
     * précondition est vérifiée par une assertion en compilation Debug.
     */
    void step(std::span<const bool> jump_actions);

    /* Avance un monde à un seul oiseau d'un pas fixe avec l'action indiquée. */
    void step_single(bool jump);

    /*
     * Renvoie les entrées normalisées du réseau pour l'oiseau indexé.
     * index doit être inférieur au nombre d'oiseaux (assertion en Debug).
     * Valeurs retournées : écart vertical au centre du prochain passage divisé
     * par la hauteur du monde, distance au prochain tuyau divisée par son
     * espacement, puis vitesse verticale divisée par la vitesse maximale de chute.
     * En l'absence de prochain tuyau, les deux premières valeurs valent 0 et 1.
     */
    std::array<double, 3> get_sensors(std::size_t bird_index) const noexcept;

    /* Indique si aucun oiseau ne peut plus continuer la manche. */
    bool all_dead() const noexcept {
        return alive_count_ == 0;
    }

    /* Renvoie le nombre d'oiseaux encore vivants. */
    std::size_t alive_count() const noexcept {
        return alive_count_;
    }

    /* Renvoie la configuration physique utilisée par ce monde. */
    const Config &config() const noexcept {
        return cfg_;
    }

    /* Renvoie une vue en lecture seule sur les oiseaux, dans leur ordre d'index. */
    std::span<const Bird> birds() const noexcept {
        return birds_;
    }

    /* Renvoie une vue en lecture seule sur les tuyaux, dans leur ordre courant. */
    std::span<const Pipe> pipes() const noexcept {
        return pipes_;
    }

    /* Renvoie le nombre de pas de simulation écoulés depuis le dernier reset. */
    std::size_t tick() const noexcept {
        return tick_;
    }

private:
    /* Tire uniformément une ordonnée de passage en respectant les marges verticales. */
    double random_gap_y();
    /* Renvoie le tuyau le plus proche qui n'a pas encore complètement dépassé les oiseaux. */
    const Pipe *next_pipe() const noexcept;
    /* Détermine le chevauchement circulaire entre un oiseau et un tuyau ou une limite du monde. */
    bool collides(const Bird& bird, const Pipe& pipe) const noexcept;

    /* Paramètres du monde, conservés par valeur. */
    Config cfg_;
    /* Générateur utilisé pour créer les ouvertures aléatoires des tuyaux. */
    std::mt19937_64 rng_;
    /* Oiseaux simulés ; leurs indices correspondent aux actions fournies à step(). */
    std::vector<Bird> birds_;
    /* Tuyaux présents dans le monde et recyclés lorsqu'ils sortent à gauche. */
    std::vector<Pipe> pipes_;
    /* Nombre d'oiseaux vivants, maintenu lors des collisions et réinitialisations. */
    std::size_t alive_count_{0};
    /* Nombre de pas écoulés dans la manche courante. */
    std::size_t tick_{0};
};
