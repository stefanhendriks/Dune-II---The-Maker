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

#include <cstddef>
#include <optional>
#include <random>
#include <span>
#include <vector>

/* Méthode appliquée à chaque poids sélectionné pour mutation. */
enum class MutationMethod {
    /* Ajoute une perturbation tirée selon une distribution normale autour de 0. */
    Gaussian,
    /* Remplace le poids par une nouvelle valeur aléatoire dans [-0.5, 0.5]. */
    Reset
};

/* Méthode utilisée pour combiner les poids de deux parents. */
enum class CrossoverMethod {
    /* Sélectionne chaque poids auprès d'un seul des deux parents. */
    Uniform,
    /* Interpole chaque poids entre les valeurs des deux parents. */
    Blend
};

/* Paramètres de mutation, croisement, sélection et élitisme. */
struct GannGeneticsConfig {
    /* Probabilité qu'un poids soit muté. Clampée dans [0, 1] par le constructeur.
       Une valeur NaN ou infinie devient 0. */
    float mutation_rate{0.05F};

    /* Écart-type d'une mutation gaussienne. Doit être fini et positif ou nul.
       Une valeur négative ou invalide devient 0. */
    float mutation_strength{0.10F};

    /* Opération appliquée aux poids mutés. */
    MutationMethod mutation_method{MutationMethod::Gaussian};

    /* Probabilité qu'un poids de l'enfant soit issu du croisement.
       Clampée dans [0, 1] par le constructeur. */
    float crossover_rate{0.80F};

    /* Opération utilisée pour créer les poids de l'enfant. */
    CrossoverMethod crossover_method{CrossoverMethod::Uniform};

    /* Nombre de participants du tournoi. Les valeurs nulles deviennent 1. */
    std::size_t tournament_size{3};

    /* Nombre maximum d'individus conservés par élitisme.
       Ajusté à la taille disponible lors de la sélection. */
    std::size_t elite_count{10};
};

/* Opérations génétiques appliquées aux réseaux Gann. */
class GannGenetics {
public:
    /* Construit les paramètres génétiques normalisés.
       Les probabilités sont limitées à [0, 1], la force de mutation est validée,
       et tournament_size est au minimum égal à 1. */
    explicit GannGenetics(const GannGeneticsConfig& config);

    /* Mut e le réseau en place.
       Chaque poids est considéré séparément. Avec Gaussian, on ajoute une
       perturbation normale. Avec Reset, on remplace le poids par une valeur
       uniforme dans [-0.5, 0.5]. rng doit être fourni par l'appelant. */
    void mutate(Gann& network, std::mt19937_64& rng) const;

    /* Croise deux parents compatibles.
       Les configurations doivent avoir les mêmes couches et activations.
       Retourne un nouvel enfant possédant la topologie de parent_a.
       Retourne std::nullopt si les topologies diffèrent, si les poids ont
       des tailles différentes ou si l'enfant ne peut pas être créé. */
    std::optional<Gann> crossover(const Gann& parent_a, const Gann& parent_b, std::mt19937_64& rng) const;

    /* Sélectionne un gagnant par tournoi pour maximiser la fitness.
       fitness[i] est la valeur associée à l'individu i. Les valeurs NaN et
       infinies sont ignorées. Retourne std::nullopt si le tableau est vide
       ou ne contient aucune valeur finie. */
    std::optional<std::size_t> select_tournament(std::span<const float> fitness, std::mt19937_64& rng) const;

    /* Retourne les indices des meilleurs individus de fitness décroissante.
       Les valeurs NaN et infinies sont exclues. Le nombre d'indices ne dépasse
       ni elite_count ni le nombre de valeurs finies disponibles. */
    std::vector<std::size_t> select_elites(std::span<const float> fitness) const;

    /* Retourne la configuration normalisée utilisée par cet objet. */
    const GannGeneticsConfig &config() const noexcept;

private:
    GannGeneticsConfig config_;
};