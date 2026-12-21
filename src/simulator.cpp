#include "../include/simulator.h"
#include <iostream>

Simulator::Simulator() {
    m_engine = nullptr;
    m_vehicle = nullptr;
    m_transmission = nullptr;
    m_system = nullptr;

    m_physicsProcessingTime = 0;

    m_simulationSpeed = 1.0;
    // Use um alvo mais conservador; 0.1 pode induzir jitter se o custo variar muito.
    m_targetSynthesizerLatency = 1;

    // 10000 é pesado demais para rodar em tempo real com render + Unity + gameplay.
    // Deixe o plugin (ou script) sobrescrever, mas o default aqui não deve ser absurdo.
    m_simulationFrequency = 3500;

    m_audioSampleRate = 48000;

    // Em áudio, estabilidade > "caçar" latência. Se quiser manter true, o bloco abaixo impede sub-step.
    m_useAdaptiveSteps = true;

    m_steps = 1;
    m_currentIteration = 0;

    m_filteredEngineSpeed = 0.0;
    m_dynoTorqueSamples = nullptr;
    m_lastDynoTorqueSample = 0;
}

Simulator::~Simulator() {
    assert(m_system == nullptr);
    assert(m_dynoTorqueSamples == nullptr);
}

void Simulator::initialize(const Parameters &params) {
    if (params.systemType == SystemType::NsvOptimized) {
        atg_scs::OptimizedNsvRigidBodySystem *system =
            new atg_scs::OptimizedNsvRigidBodySystem;
        system->initialize(
            new atg_scs::GaussSeidelSleSolver);
        m_system = system;
    }
    else {
        atg_scs::GenericRigidBodySystem *system =
            new atg_scs::GenericRigidBodySystem;
        system->initialize(
            new atg_scs::GaussianEliminationSleSolver,
            new atg_scs::NsvOdeSolver);
        m_system = system;
    }

    m_dynoTorqueSamples = new double[DynoTorqueSamples];
    for (int i = 0; i < DynoTorqueSamples; ++i) {
        m_dynoTorqueSamples[i] = 0.0;
    }
}

void Simulator::loadSimulation(Engine *engine, Vehicle *vehicle, Transmission *transmission) {
    m_engine = engine;
    m_vehicle = vehicle;
    m_transmission = transmission;
}

void Simulator::releaseSimulation() {
    m_synthesizer.endAudioRenderingThread();
    if (m_system != nullptr) m_system->reset();

    destroy();
}

void Simulator::startFrame(double dt) {
    if (m_engine == nullptr) {
        m_steps = 0;
        return;
    }

    m_simulationStart = std::chrono::steady_clock::now();
    m_currentIteration = 0;

    // IMPORTANTE: não ajuste input sample rate a cada frame aqui (pode ser caro/instável).
    // O inputSampleRate já é definido em initializeSynthesizer() via getSimulationFrequency().

    const double timestep = getTimestep();

    // Base steps: sempre suficiente para cobrir dt (ceil evita under-step).
    const int baseSteps = std::max(1, (int)std::ceil((dt * m_simulationSpeed) / timestep));
    m_steps = baseSteps;

    if (m_useAdaptiveSteps) {
        const double targetLatency = getSynthesizerInputLatencyTarget();
        const double lat = m_synthesizer.getLatency();

        // Regra: só aumenta steps quando latência está baixa.
        // NÃO reduz abaixo do baseSteps (reduzir é receita para starving / jitter).
        if (lat < targetLatency) {
            m_steps = std::max(baseSteps, (int)std::ceil(baseSteps * 1.10));
        }
    }

    // Log simulation info
    std::cout << "[Simulator] Frame dt: " << dt << ", baseSteps: " << baseSteps << ", final steps: " << m_steps << ", latency: " << m_synthesizer.getLatency() << std::endl;

    if (m_steps > 0) {
        for (int i = 0; i < m_engine->getIntakeCount(); ++i) {
            m_engine->getIntake(i)->m_flowRate = 0;
        }
    }
}

bool Simulator::simulateStep() {
    if (getCurrentIteration() >= simulationSteps()) {
        auto s1 = std::chrono::steady_clock::now();

        const long long lastFrame =
            std::chrono::duration_cast<std::chrono::microseconds>(s1 - m_simulationStart).count();
        m_physicsProcessingTime = m_physicsProcessingTime * 0.98 + 0.02 * lastFrame;

        return false;
    }

    const double timestep = getTimestep();
    m_system->process(timestep, 1);

    m_engine->update(timestep);
    m_vehicle->update(timestep);
    m_transmission->update(timestep);

    updateFilteredEngineSpeed(timestep);

    Crankshaft *outputShaft = m_engine->getOutputCrankshaft();
    outputShaft->resetAngle();

    for (int i = 0; i < m_engine->getCrankshaftCount(); ++i) {
        Crankshaft *shaft = m_engine->getCrankshaft(i);

        // Correct drift (temporary hack)
        shaft->m_body.theta = outputShaft->m_body.theta;
    }

    const int index =
        static_cast<int>(std::floor(DynoTorqueSamples * outputShaft->getCycleAngle() / (4 * constants::pi)));
    const int step = m_engine->isSpinningCw() ? 1 : -1;
    m_dynoTorqueSamples[index] = m_dyno.getTorque();

    if (m_lastDynoTorqueSample != index) {
        for (int i = m_lastDynoTorqueSample + step; i != index; i += step) {
            if (i >= DynoTorqueSamples) {
                i = -1;
                continue;
            }
            else if (i < 0) {
                i = DynoTorqueSamples;
                continue;
            }

            m_dynoTorqueSamples[i] = m_dyno.getTorque();
        }

        m_lastDynoTorqueSample = index;
    }

    simulateStep_();

    writeToSynthesizer();

    ++m_currentIteration;
    return true;
}

double Simulator::getTotalExhaustFlow() const {
    return 0.0;
}

int Simulator::readAudioOutput(int samples, int16_t *target) {
    return m_synthesizer.readAudioOutput(samples, target);
}

void Simulator::endFrame() {
    m_synthesizer.endInputBlock();
}

void Simulator::destroy() {
    m_synthesizer.destroy();
}

void Simulator::startAudioRenderingThread() {
    m_synthesizer.startAudioRenderingThread();
}

void Simulator::endAudioRenderingThread() {
    m_synthesizer.endAudioRenderingThread();
}

void Simulator::setAudioSampleRate(int sampleRate) {
    m_audioSampleRate = (sampleRate > 0) ? sampleRate : 44100;
}

void Simulator::reinitializeSynthesizer() {
    if (m_engine == nullptr) return;
    m_synthesizer.destroy();
    initializeSynthesizer();
}

double Simulator::getSynthesizerInputLatencyTarget() const {
    return m_targetSynthesizerLatency;
}

double Simulator::getFilteredDynoTorque() const {
    if (m_dynoTorqueSamples == nullptr) return 0;

    double averageTorque = 0;
    for (int i = 0; i < DynoTorqueSamples; ++i) {
        averageTorque += m_dynoTorqueSamples[i];
    }

    return averageTorque / DynoTorqueSamples;
}

double Simulator::getDynoPower() const {
    return (m_engine != nullptr)
        ? getFilteredDynoTorque() * m_engine->getSpeed()
        : 0;
}

double Simulator::getAverageOutputSignal() const {
    return 0.0;
}

void Simulator::initializeSynthesizer() {
    const int outputRate = (m_audioSampleRate > 0) ? m_audioSampleRate : 44100;
    const int simRate = std::max(1, getSimulationFrequency());

    // usa a latência alvo como base (segundos)
    double targetLatency = getSynthesizerInputLatencyTarget();
    if (targetLatency < 0.03) targetLatency = 0.03;
    if (targetLatency > 0.50) targetLatency = 0.50;

    auto nextPow2 = [](int v) {
        if (v <= 2) return 2;
        unsigned int x = (unsigned int)v - 1u;
        x |= x >> 1;  x |= x >> 2;  x |= x >> 4;
        x |= x >> 8;  x |= x >> 16;
        return (int)(x + 1u);
    };

    auto clampi = [](int v, int lo, int hi) {
        return (v < lo) ? lo : (v > hi) ? hi : v;
    };

    // buffers baseados na latência alvo
    int inputBuf = (int)std::ceil((double)simRate * targetLatency);
    int audioBuf = (int)std::ceil((double)outputRate * targetLatency);

    inputBuf = nextPow2(inputBuf);
    audioBuf = nextPow2(audioBuf);

    // limites práticos (ajuste se precisar)
    inputBuf = clampi(inputBuf, 256, 32768);
    audioBuf = clampi(audioBuf, 512, 65536);

    Synthesizer::Parameters synthParams;
    synthParams.audioBufferSize = audioBuf;
    synthParams.audioSampleRate = (float)outputRate;

    synthParams.inputBufferSize = inputBuf;
    synthParams.inputChannelCount = m_engine->getExhaustSystemCount();
    synthParams.inputSampleRate = (float)simRate;

    m_synthesizer.initialize(synthParams);
}


void Simulator::simulateStep_() {
}

void Simulator::updateFilteredEngineSpeed(double dt) {
    const double alpha = dt / (100 + dt);
    m_filteredEngineSpeed = alpha * m_filteredEngineSpeed + (1 - alpha) * m_engine->getRpm();
}
