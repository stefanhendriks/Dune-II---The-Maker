/*
 * Gann Genetics - Genetic operators for Gann networks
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

#include "Gann.hpp"
#include "GannGenetics.hpp"

#include <cstddef>
#include <optional>
#include <random>
#include <span>
#include <vector>

/* Configuration globale d'une population évolutive Gann. */
struct GannPopulationConfig {
    /* Nombre d'individus créés au démarrage.
       Une valeur nulle provoque l'échec de GannPopulation::create(). */
    std::size_t population_size{100};

    /* Topologie et activations utilisées pour chaque réseau de la population. */
    GannConfig network_config;

    /* Paramètres de mutation, de croisement, de tournoi et d'élitisme. */
    GannGeneticsConfig genetics_config;
};

/* Individu contenu dans une population. */
struct GannIndividual {
    /* Réseau neuronal associé à cet individu. */
    Gann network;

    /* Valeur de fitness attribuée après évaluation.
       Une fitness élevée est considérée comme meilleure. */
    float fitness{0.0F};
};

/* Résumé numérique de l'état courant de la population. */
struct GannPopulationStats {
    /* Numéro de génération courante. */
    std::size_t generation{0};

    /* Fitness maximale parmi les individus finement évalués. */
    float best_fitness{0.0F};

    /* Moyenne arithmétique des fitness de la population. */
    float average_fitness{0.0F};

    /* Fitness minimale parmi les individus finement évalués. */
    float worst_fitness{0.0F};

    /* Index de l'individu ayant la meilleure fitness. */
    std::size_t best_individual{0};
};

/*
 * Population évolutive composée de réseaux Gann.
 *
 * Un cycle complet est : création, affectation de toutes les fitness,
 * evolution(), puis affectation des nouvelles fitness pour la génération suivante.
 */
class GannPopulation {
public:

    /* Crée une population complète avec des réseaux initialisés par randomize(rng).
       Retourne std::nullopt si population_size vaut 0 ou si une topologie est invalide. */
    static std::optional<GannPopulation> create(const GannPopulationConfig& config, std::mt19937_64& rng);

    /* Affecte la fitness d'un individu précis.
       index doit désigner un individu existant. */
    void set_fitness(std::size_t individual, float fitness);

    /* Affecte toutes les fitness de la population dans l'ordre des individus.
       Le tableau doit contenir exactement population_size éléments. Une taille
       incorrecte invalide l'ensemble des données d'évaluation courantes. */
    void set_fitness(std::span<const float> fitness);

    /* Produit la génération suivante si toutes les individus ont été évalués.
       Elle conserve les élites, puis complète la population par sélection,
       croisement et mutation. Retourne false si l'évaluation est incomplète,
       ou si la génération suivante ne peut pas être construite. */
    bool evolve(std::mt19937_64& rng);

    /* Retourne le nombre d'individus de la population. */
    std::size_t size() const noexcept;

    /* Retourne le numéro de génération courante, initialement égal à 0. */
    std::size_t generation() const noexcept;

    /* Retourne l'individu à index en lecture seule.
       index doit être strictement inférieur à size(). */
    const GannIndividual &individual(std::size_t index) const;

    /* Retourne l'individu à index avec accès modifiable.
       index doit être strictement inférieur à size(). */
    GannIndividual &individual(std::size_t index);

    /* Retourne une vue en lecture seule sur tous les individus. */
    std::span<const GannIndividual> individuals() const noexcept;

    /* Calcule les statistiques des fitness de la génération courante.
       Les valeurs sont prises directement depuis les derniers individus évalués. */
    GannPopulationStats statistics() const;

    /* Retourne l'individu ayant la meilleure fitness courante,
       ou nullptr si la population est vide. */
    const GannIndividual *best_individual() const noexcept;

    /* Retourne la configuration utilisée par la population. */
    const GannPopulationConfig &config() const noexcept;

private:
    explicit GannPopulation(const GannPopulationConfig& config);

    GannPopulationConfig config_;

    GannGenetics genetics_;

    std::vector<GannIndividual> individuals_;
    std::vector<bool> fitness_evaluated_;

    std::size_t generation_{0};

    bool evaluated_{false};
    std::size_t evaluated_count_{0};
};