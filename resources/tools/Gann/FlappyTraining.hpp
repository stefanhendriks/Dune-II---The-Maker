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

#include "GannPopulation.hpp"
#include "World.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>

/*
 * Orchestre l'évaluation de réseaux Gann dans le monde Flappy et leur évolution.
 * Chaque réseau contrôle l'oiseau de même index dans la population.
 */
class FlappyTraining {
public:
    /*
     * Crée la population et le monde associé.
     * config est transmise à GannPopulation ; la topologie doit avoir 3 entrées
     * (capteurs Flappy) et 1 sortie (décision de saut).
     * seed initialise la population, le générateur génétique et le parcours
     * reproductible des manches. target_pipes est le nombre de tuyaux qu'un
     * oiseau doit franchir pour arrêter définitivement l'entraînement.
     * Lève std::invalid_argument si la population, la topologie ou la cible
     * n'est pas valide.
     */
    FlappyTraining(const GannPopulationConfig& config, std::uint64_t seed, std::size_t target_pipes = 1000);

    /*
     * Évalue une action par oiseau vivant puis avance le monde d'un tick.
     * Retourne false si la manche continue, true si une génération est terminée
     * (la population évolue et le monde est réinitialisé) ou si un oiseau atteint
     * target_pipes (la population et le monde gagnants sont conservés).
     * Après l'arrêt définitif, les appels suivants retournent false sans avancer.
     * last_stats() contient les statistiques de la manche évaluée.
     */
    bool step();

    /* Renvoie en lecture seule le monde de la manche courante ou gagnante. */
    const World &world() const noexcept {
        return world_;
    }

    /* Renvoie en lecture seule la population courante ou la population gagnante. */
    const GannPopulation &population() const noexcept {
        return population_;
    }

    /*
     * Renvoie les statistiques de la dernière génération évaluée, ou nullopt
     * tant qu'aucune manche complète n'a encore été évaluée.
     */
    const std::optional<GannPopulationStats> &last_stats() const noexcept {
        return last_stats_;
    }

    /* Indique si l'objectif de tuyaux est atteint et l'entraînement arrêté. */
    bool completed() const noexcept {
        return completed_;
    }

    /* Renvoie l'objectif de tuyaux franchis par un seul oiseau au cours d'une manche. */
    std::size_t target_pipes() const noexcept {
        return target_pipes_;
    }

private:
    /* Graine réutilisée pour recréer le même parcours à chaque génération. */
    std::uint64_t seed_;
    /* Nombre de tuyaux à franchir pour déclarer la victoire. */
    std::size_t target_pipes_;
    /* Générateur aléatoire partagé par l'initialisation et l'évolution génétique. */
    std::mt19937_64 rng_;
    /* Réseaux Gann, scores de fitness et configuration génétique. */
    GannPopulation population_;
    /* Monde simulant un oiseau par individu de la population. */
    World world_;
    /* Tampon des actions de saut, indexé comme les oiseaux et les réseaux. */
    std::unique_ptr<bool[]> actions_;
    /* Dernières statistiques calculées sur une génération complètement évaluée. */
    std::optional<GannPopulationStats> last_stats_;
    /* Vrai dès qu'un oiseau atteint target_pipes_ ; empêche toute évolution ultérieure. */
    bool completed_{false};
};