/*
 * Gann - Genetic Artificial Neural Network
 *
 * A modern C++ implementation of a feedforward neural network.
 *
 * Gann is a modified C++ implementation.
 * Based on and adapted from the design and implementation
 * of Genann by Lewis Van Winkle (codeplea).
 *
 * Original project:
 * https://github.com/codeplea/genann
 *
 * Gann extends the original implementation with modern C++
 * features, flexible network topologies and external workspaces.
 *
 * This is an independent modified implementation, not the
 * original Genann library.
 *
 * Copyright (c) 2026 Mira
 *
 */

#pragma once

#include <cstddef>
#include <iosfwd>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <vector>

/* Fonction d'activation appliquée à la somme pondérée d'une couche. */
enum class Activation {
    /* 1 / (1 + exp(-x)). */
    Sigmoid,
    /* Sigmoid rapide calculée à partir d'une table de recherche. */
    SigmoidCached,
    /* Retourne x sans modification. */
    Linear,
    /* Retourne 1 lorsque x est strictement positif, sinon 0. */
    Threshold,
    /* Tangente hyperbolique. */
    Tanh,
    /* Retourne x lorsqu'il est positif, sinon 0. */
    Relu
};

/* Configuration complète d'un réseau Gann. */
struct GannConfig {
    /* Nombre de neurones de chaque couche, de l'entrée vers la sortie.
       Exemple : {3, 5, 2, 1} crée une entrée de 3 neurones,
       deux couches cachées de 5 et 2 neurones, puis une sortie de 1 neurone. */
    std::vector<std::size_t> layers;

    /* Fonction d'activation utilisée pour les couches cachées. */
    Activation hidden_activation{Activation::SigmoidCached};

    /* Fonction d'activation utilisée pour la couche de sortie. */
    Activation output_activation{Activation::SigmoidCached};
};

/*
 * Genetic Artificial Neural Network.
 *
 * Implémentation légère de réseau neuronal à propagation avant, rétropropagation
 * et couches de tailles variables. Chaque connexion possède un poids, et chaque
 * neurone possède un poids de biais stocké comme poids indépendant.
 */
class Gann {
public:
    /* Limite maximale admise pour une dimension de couche. */
    static constexpr std::size_t kMaxDimension = (1ULL << 20);

    /* Valide la configuration, calcule les tailles internes et crée un réseau.
       Retourne std::nullopt si la topologie ou ses dimensions sont invalides. */
    static std::optional<Gann> create(const GannConfig& config);

    /* Charge un réseau sauvegardé au format Gann2 depuis un flux.
       Retourne std::nullopt si l'en-tête, la topologie, les activations ou les poids
       sont invalides ; error, s'il est fourni, reçoit alors la raison. Voir FORMAT.md. */
    static std::optional<Gann> load(std::istream& in, std::string* error = nullptr);

    /* Sauvegarde les couches, les activations et tous les poids au format Gann2. */
    bool save(std::ostream& out) const;

    /* Remplace tous les poids par des valeurs aléatoires uniformes dans [-0.5, 0.5].
       Utilise un générateur aléatoire initialisé automatiquement. */
    void randomize();

    /* Remplace tous les poids avec les valeurs générées par rng,
       uniformément choisies dans [-0.5, 0.5]. */
    void randomize(std::mt19937_64& rng);

    /* Exécute une propagation avant avec les valeurs inputs.
       inputs doit contenir exactement autant d'éléments que la couche d'entrée
       et des valeurs finies ; les poids doivent également être finis.
       Cette méthode est optimisée pour les appels fréquents : aucune vérification
       de NaN, d'infini ou de taille n'est effectuée à l'exécution. */
    std::span<const float> run(std::span<const float> inputs);

    /* Exécute une propagation avant pure avec un buffer externe workspace.
       Cette surcharge est const : elle ne modifie ni les poids ni l'état interne.
       inputs doit avoir la taille de l'entrée et contenir des valeurs finies.
       Aucun contrôle de validation n'est effectué dans la boucle hot-path.
       workspace est redimensionné si nécessaire. */
    std::span<const float> run(std::span<const float> inputs, std::vector<float> &workspace) const;

    /* Effectue une rétropropagation sur un exemple.
       inputs et desired_outputs doivent avoir les tailles des couches correspondantes.
       Toutes les valeurs doivent être finies; learning_rate doit être fini et positif ou nul.
       Des assertions vérifient ces préconditions dans les builds Debug. */
    void train(std::span<const float> inputs, std::span<const float> desired_outputs, float learning_rate);

    /* Retourne la configuration utilisée par le réseau. */
    const GannConfig &config() const noexcept;

    /* Retourne le nombre total de poids, poids de biais compris. */
    std::size_t total_weights() const noexcept;

    /* Retourne le nombre total de neurones dans toutes les couches. */
    std::size_t total_neurons() const noexcept;

    /* Retourne une vue modifiable sur tous les poids. */
    std::span<float> weights() noexcept;

    /* Retourne une vue en lecture seule sur tous les poids. */
    std::span<const float> weights() const noexcept;

    /* Retourne une vue en lecture seule sur les sorties de la dernière couche,
       telles que produites par le dernier appel à run() ou train(). */
    std::span<const float> last_outputs() const noexcept;

    /* Change la fonction d'activation des couches cachées. */
    void set_hidden_activation(Activation act) noexcept;

    /* Change la fonction d'activation de la couche de sortie. */
    void set_output_activation(Activation act) noexcept;

private:
    /* Constructeur interne : utiliser create() pour valider la configuration. */
    explicit Gann(const GannConfig& config, std::size_t total_weights, std::size_t total_neurons);

    /* Remplit un buffer avec les valeurs calculées pour toutes les couches. */
    void forward_into(std::span<const float> inputs, std::span<float> outputs) const noexcept;

    /* Topologie et fonctions d'activation du réseau. */
    GannConfig config_;

    /* Poids de toutes les connexions et biais, assemblés dans un tableau contigu. */
    std::vector<float> weights_;

    /* Dernières valeurs calculées pour toutes les couches. */
    std::vector<float> outputs_;

    /* Erreurs locales utilisées pendant l'entraînement par rétropropagation. */
    std::vector<float> deltas_;
};
