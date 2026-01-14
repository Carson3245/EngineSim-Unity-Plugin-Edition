#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif

#include "../include/engine.h"
#include "../include/vehicle.h"
#include "../include/transmission.h"
#include "../include/simulator.h"

#ifdef _WIN32
#include <windows.h>
#endif
#include <iostream>
#include "../include/units.h"
#include "../include/exhaust_system.h"
#include "../include/impulse_response.h"
#include "../include/ignition_module.h"
#include "../include/synthesizer.h"
#include "../dependencies/submodules/delta-studio/include/yds_windows_audio_wave_file.h"
#include "../scripting/include/compiler.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <filesystem>
#include <fstream>

#if defined(_WIN32)
#include <windows.h>
#include <mmsystem.h>
#include <avrt.h>
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "avrt.lib")
#endif

#if defined(_WIN32)
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif
#endif

#if defined(_WIN32)
#define ENGINE_SIM_API extern "C" __declspec(dllexport)
#else
#define ENGINE_SIM_API extern "C" __attribute__((visibility("default")))
#endif

namespace {
	constexpr int kDefaultSampleRate = 44100;

	// NÃO aumente isso "no alto": piora dropouts por CPU.
	// O "alto" aqui é buffer/latência, não simFrequency.
	constexpr int kMaxSimulationFrequency = 10000;

	constexpr int kRenderMaxIterations = 8;
	constexpr int kRenderSafetyFrames = 1024;

	// Otimizado para estabilidade (não para latência mínima)
	// Target menor para reduzir pressão no sistema
	// Nota: target é em SAMPLES (frames * channels), então frames = target (mono = 1 canal)
	constexpr int kDefaultTargetFrames = 6144; // ~128ms @ 48k mono (reduzido para estabilidade)
	constexpr int kMinChunkFrames      = 1024; // ~21ms @ 48k

	static std::mutex g_errorMutex;
	static std::string g_lastError;

	static inline void SetError(const std::string &msg) {
		std::lock_guard<std::mutex> lk(g_errorMutex);
		g_lastError = msg;
	}

	static inline const char *GetErrorCStr() {
		std::lock_guard<std::mutex> lk(g_errorMutex);
		return g_lastError.c_str();
	}

	static inline uint32_t NextPow2(uint32_t v) {
		if (v <= 2u) return 2u;
		v--;
		v |= v >> 1;
		v |= v >> 2;
		v |= v >> 4;
		v |= v >> 8;
		v |= v >> 16;
		v++;
		return v;
	}

	static std::string ReadErrorLog() {
		std::ifstream err("error_log.log");
		if (!err.is_open()) return std::string();
		std::string line;
		std::string out;
		while (std::getline(err, line)) {
			if (!out.empty()) out += "\n";
			out += line;
		}
		return out;
	}

#if defined(_WIN32)
	static std::atomic<int> g_timerRef{0};

	static inline void HighResTimer_Acquire() {
		if (g_timerRef.fetch_add(1, std::memory_order_relaxed) == 0) {
			timeBeginPeriod(1);
		}
	}

	static inline void HighResTimer_Release() {
		if (g_timerRef.fetch_sub(1, std::memory_order_relaxed) == 1) {
			timeEndPeriod(1);
		}
	}

	struct ProAudioThreadGuard {
		HANDLE task = nullptr;
		DWORD taskIndex = 0;

		ProAudioThreadGuard() {
			// MMCSS "Pro Audio"
			task = AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIndex);
			if (task) {
				AvSetMmThreadPriority(task, AVRT_PRIORITY_CRITICAL);
			}
			// fallback (ainda ajuda um pouco)
			SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
		}

		~ProAudioThreadGuard() {
			if (task) AvRevertMmThreadCharacteristics(task);
		}
	};
#endif
}

struct EngineSimInstance {
	Engine *engine = nullptr;
	Vehicle *vehicle = nullptr;
	Transmission *transmission = nullptr;
	Simulator *simulator = nullptr;
	int sampleRate = kDefaultSampleRate;

	// Buffer circular simples para áudio - mais robusto que ring buffer
	std::vector<float> audioBuffer;
	std::atomic<int> readPos { 0 };
	std::atomic<int> writePos { 0 };
	std::atomic<int> bufferedSamples { 0 };
	std::mutex bufferMutex;

	// Thread simples para renderização
	std::thread renderThread;
	std::atomic<bool> renderRunning { false };
	std::condition_variable cv;
	std::mutex cvMutex;

	// Configuração
	std::atomic<int> targetFrames { kDefaultTargetFrames };

	// Stats
	std::atomic<int> totalRenders { 0 };
	std::atomic<int> bufferUnderruns { 0 };

	// Controls
	std::atomic<float> throttle { 0.0f };
	std::atomic<float> targetRpm { 0.0f };
	std::atomic<int> gear { 0 };
	std::atomic<float> clutch { 1.0f };
	std::atomic<int> starter { 0 };
	std::atomic<int> ignition { 1 };

#if defined(_WIN32)
	bool acquiredHiResTimer = false;
#endif
};

namespace {
	static inline void EnsureBuffers(EngineSimInstance *instance) {
		const int bufferSize = instance->sampleRate * 4; // 4 segundos de áudio (buffer grande)
		if (instance->audioBuffer.size() < static_cast<size_t>(bufferSize)) {
			instance->audioBuffer.resize(bufferSize);
			std::fill(instance->audioBuffer.begin(), instance->audioBuffer.end(), 0.0f);
		}
	}

	static inline void SwapBuffers(EngineSimInstance *instance) {
		// Não necessário para buffer circular
	}

	static inline bool GetBufferData(EngineSimInstance *instance, float **buffer, int *size) {
		// Não necessário para buffer circular
		return false;
	}

	static inline void ApplyControls(EngineSimInstance *instance) {
		const float throttle = instance->throttle.load(std::memory_order_relaxed);
		const float rpm      = instance->targetRpm.load(std::memory_order_relaxed);
		const int gear       = instance->gear.load(std::memory_order_relaxed);
		const float clutch   = instance->clutch.load(std::memory_order_relaxed);
		const int starter    = instance->starter.load(std::memory_order_relaxed);
		const int ignition   = instance->ignition.load(std::memory_order_relaxed);

		instance->engine->setThrottle(std::max(0.0f, std::min(1.0f, throttle)));
		// IMPORTANTE: Ignition SEMPRE ativa para renderizar som do motor
		instance->engine->getIgnitionModule()->m_enabled = true;
		instance->simulator->m_starterMotor.m_enabled = (starter != 0);
		instance->transmission->setClutchPressure(std::max(0.0f, std::min(1.0f, clutch)));

		if (gear != instance->transmission->getGear()) {
			instance->transmission->changeGear(gear);
		}
	}

	static inline void SetThreadName(const char *name) {
#if defined(_WIN32)
		// No-op para Windows, ou implementar se necessário
#endif
	}

	static void RenderThreadMain(EngineSimInstance *instance) {
		SetThreadName("EngineSim-Render");

#if defined(_WIN32)
		ProAudioThreadGuard audioGuard;
#endif

		SetError("Render thread started");

		const int bufferSize = static_cast<int>(instance->audioBuffer.size());
		const int kMaxChunkFrames = 4096;
		const int kMaxSimFrames = instance->sampleRate / 10;
		const int kMaxSteps = 512;
		const int targetFill = std::min(bufferSize / 2, 16384);

		std::vector<int16_t> monoChunk(kMaxChunkFrames);

		while (instance->renderRunning.load(std::memory_order_acquire)) {
			ApplyControls(instance);

			int buffered = instance->bufferedSamples.load(std::memory_order_acquire);
			int availableSpace = bufferSize - buffered;

			if (buffered < targetFill && availableSpace > 0) {
				int chunkFrames = std::min(targetFill - buffered, kMaxChunkFrames);
				chunkFrames = std::min(chunkFrames, availableSpace);

				if (chunkFrames > 0) {
					int simFrames = std::min(chunkFrames + kRenderSafetyFrames, kMaxSimFrames);
					const double dt = static_cast<double>(simFrames) / static_cast<double>(instance->sampleRate);

					instance->simulator->startFrame(dt);

					int steps = 0;
					while (instance->simulator->simulateStep()) {
						if (++steps >= kMaxSteps) break;
					}

					instance->simulator->endFrame();

					// Renderizar múltiplas vezes
					for (int i = 0; i < 4; ++i) {
						instance->simulator->synthesizer().renderAudioIfReady();
					}

					int readFrames = instance->simulator->readAudioOutput(chunkFrames, monoChunk.data());

					{
						std::lock_guard<std::mutex> lock(instance->bufferMutex);

						int bufferedNow = instance->bufferedSamples.load(std::memory_order_relaxed);
						int spaceNow = bufferSize - bufferedNow;
						int writeFrames = std::min(readFrames, spaceNow);

						if (writeFrames > 0) {
							int writePos = instance->writePos.load(std::memory_order_relaxed);

							for (int i = 0; i < writeFrames; ++i) {
								const float sample = static_cast<float>(monoChunk[i]) / 32768.0f;
								instance->audioBuffer[writePos] = sample;
								writePos = (writePos + 1) % bufferSize;
							}

							instance->writePos.store(writePos, std::memory_order_relaxed);
							instance->bufferedSamples.store(bufferedNow + writeFrames, std::memory_order_relaxed);
						}
					}

					instance->totalRenders.fetch_add(1, std::memory_order_relaxed);
				}
			} else {
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
			}
		}

		::SetError("Render thread stopped");
	}
}

ENGINE_SIM_API const char *EngineSim_GetLastError() {
	return GetErrorCStr();
}

ENGINE_SIM_API const char *EngineSim_GetVersion() {
	return "engine-sim-plugin";
}

ENGINE_SIM_API void *EngineSim_Create(const char *scriptPath, int sampleRate) {
	SetError("");

	if (scriptPath == nullptr || scriptPath[0] == '\0') {
		SetError("EngineSim_Create: script path is empty");
		return nullptr;
	}

	const int resolvedSampleRate = (sampleRate > 0) ? sampleRate : kDefaultSampleRate;

	if (!std::filesystem::exists(scriptPath)) {
		SetError(std::string("EngineSim_Create: script not found: ") + scriptPath);
		return nullptr;
	}

	Engine *engine = nullptr;
	Vehicle *vehicle = nullptr;
	Transmission *transmission = nullptr;

#ifdef ATG_ENGINE_SIM_PIRANHA_ENABLED
	es_script::Compiler compiler;
	compiler.initialize();
	const bool compiled = compiler.compile(scriptPath);
	if (compiled) {
		const es_script::Compiler::Output output = compiler.execute();
		engine = output.engine;
		vehicle = output.vehicle;
		transmission = output.transmission;
	} else {
		const std::string err = ReadErrorLog();
		SetError(err.empty()
			? "EngineSim_Create: script compile failed (no error_log.log contents)"
			: ("EngineSim_Create: script compile failed:\n" + err));
		compiler.destroy();
		return nullptr;
	}
	compiler.destroy();
#else
	SetError("EngineSim_Create: scripting disabled (PIRANHA not enabled)");
	return nullptr;
#endif

	if (engine == nullptr) {
		SetError("EngineSim_Create: script did not create an engine");
		return nullptr;
	}

	if (vehicle == nullptr) {
		Vehicle::Parameters vehParams;
		vehParams.mass = units::mass(1597, units::kg);
		vehParams.diffRatio = 3.42;
		vehParams.tireRadius = units::distance(10, units::inch);
		vehParams.dragCoefficient = 0.25;
		vehParams.crossSectionArea = units::distance(6.0, units::foot) * units::distance(6.0, units::foot);
		vehParams.rollingResistance = 2000.0;
		vehicle = new Vehicle;
		vehicle->initialize(vehParams);
	}

	if (transmission == nullptr) {
		static const double gearRatios[] = { 2.97, 2.07, 1.43, 1.00, 0.84, 0.56 };
		Transmission::Parameters tParams;
		tParams.GearCount = 6;
		tParams.GearRatios = gearRatios;
		tParams.MaxClutchTorque = units::torque(1000.0, units::ft_lb);
		transmission = new Transmission;
		transmission->initialize(tParams);
	}

	engine->calculateDisplacement();
	Simulator *simulator = engine->createSimulator(vehicle, transmission);
	if (simulator == nullptr) {
		SetError("EngineSim_Create: failed to create simulator");
		return nullptr;
	}

	// Frequência de simulação: reduzida drasticamente para estabilidade
	// 1000Hz = equilíbrio entre qualidade e performance extrema
	const int simFrequency = std::min(1000, kMaxSimulationFrequency);
	simulator->setSimulationFrequency(simFrequency);
	simulator->setSimulationSpeed(1.0);

	// Latência balanceada: suficiente para não underrun, mas não excessiva
	simulator->setUseAdaptiveSteps(true);
	simulator->setTargetSynthesizerLatency(1.0);

	simulator->setAudioSampleRate(resolvedSampleRate);
	simulator->reinitializeSynthesizer();

	// Usar thread interna do synthesizer para melhor estabilidade
	// simulator->endAudioRenderingThread();

	Synthesizer::AudioParameters audioParams = simulator->synthesizer().getAudioParameters();
	audioParams.inputSampleNoise = static_cast<float>(engine->getInitialJitter());
	audioParams.airNoise = static_cast<float>(engine->getInitialNoise());
	audioParams.dF_F_mix = static_cast<float>(engine->getInitialHighFrequencyGain());
	simulator->synthesizer().setAudioParameters(audioParams);

	for (int i = 0; i < engine->getExhaustSystemCount(); ++i) {
		ImpulseResponse *response = engine->getExhaustSystem(i)->getImpulseResponse();
		if (response == nullptr) continue;

		ysWindowsAudioWaveFile waveFile;
		if (waveFile.OpenFile(response->getFilename().c_str()) != ysAudioFile::Error::None) continue;

		waveFile.InitializeInternalBuffer(waveFile.GetSampleCount());
		waveFile.FillBuffer(0);
		waveFile.CloseFile();

		simulator->synthesizer().initializeImpulseResponse(
			reinterpret_cast<const int16_t *>(waveFile.GetBuffer()),
			waveFile.GetSampleCount(),
			response->getVolume(),
			i
		);

		waveFile.DestroyInternalBuffer();
	}

	EngineSimInstance *instance = new EngineSimInstance();
	instance->engine = engine;
	instance->vehicle = vehicle;
	instance->transmission = transmission;
	instance->simulator = simulator;
	instance->sampleRate = resolvedSampleRate;

	instance->targetFrames.store(kDefaultTargetFrames, std::memory_order_relaxed);

	EnsureBuffers(instance);

#if defined(_WIN32)
	HighResTimer_Acquire();
	instance->acquiredHiResTimer = true;
#endif

	// Renderizar buffer inicial
	{
		std::vector<int16_t> tempMonoBuffer(instance->sampleRate);
		const int initialFrames = instance->sampleRate / 2; // 0.5 segundo

		int totalRendered = 0;
		for (int iter = 0; iter < 5 && totalRendered < initialFrames; ++iter) {
			const int remaining = initialFrames - totalRendered;
			const int simFrames = remaining + kRenderSafetyFrames;

			const double dt = static_cast<double>(simFrames) / static_cast<double>(instance->sampleRate);

			// Aplicar controles iniciais (motor ligado)
			instance->ignition.store(1, std::memory_order_relaxed);
			ApplyControls(instance);

			instance->simulator->startFrame(dt);

			int stepCount = 0;
			while (instance->simulator->simulateStep() && stepCount < 50) {
				stepCount++;
			}

			instance->simulator->endFrame();

			// Renderizar áudio no synthesizer
			instance->simulator->synthesizer().renderAudio();

			const int readFrames = instance->simulator->readAudioOutput(
				remaining,
				tempMonoBuffer.data() + totalRendered
			);

			if (readFrames <= 0) break;
			totalRendered += readFrames;
		}

		// Escrever no buffer circular
		int writePos = 0;
		for (int i = 0; i < totalRendered; ++i) {
			int16_t mono = tempMonoBuffer[i];
			const float sample = static_cast<float>(mono) / 32768.0f;

			instance->audioBuffer[writePos] = sample;
			writePos = (writePos + 1) % static_cast<int>(instance->audioBuffer.size());
		}

		instance->writePos.store(writePos, std::memory_order_release);
		instance->bufferedSamples.store(totalRendered, std::memory_order_release);
	}

	instance->renderRunning.store(true, std::memory_order_release);
	instance->renderThread = std::thread(RenderThreadMain, instance);

	return instance;
}

ENGINE_SIM_API void EngineSim_Destroy(void *handle) {
	if (handle == nullptr) return;
	EngineSimInstance *instance = reinterpret_cast<EngineSimInstance *>(handle);

	instance->renderRunning.store(false, std::memory_order_release);
	instance->cv.notify_one();
	if (instance->renderThread.joinable()) {
		instance->renderThread.join();
	}

#if defined(_WIN32)
	if (instance->acquiredHiResTimer) {
		HighResTimer_Release();
		instance->acquiredHiResTimer = false;
	}
#endif

	if (instance->simulator != nullptr) {
		instance->simulator->endAudioRenderingThread();
		instance->simulator->releaseSimulation();
		delete instance->simulator;
		instance->simulator = nullptr;
	}

	if (instance->engine != nullptr) {
		instance->engine->destroy();
		delete instance->engine;
		instance->engine = nullptr;
	}

	if (instance->vehicle != nullptr) {
		delete instance->vehicle;
		instance->vehicle = nullptr;
	}

	if (instance->transmission != nullptr) {
		delete instance->transmission;
		instance->transmission = nullptr;
	}

	delete instance;
}

ENGINE_SIM_API void EngineSim_SetControls(void *handle, float throttle, float rpm, int gear, float clutch, int starter, int ignition) {
	if (handle == nullptr) return;
	EngineSimInstance *instance = reinterpret_cast<EngineSimInstance *>(handle);

	instance->throttle.store(throttle, std::memory_order_relaxed);
	instance->targetRpm.store(rpm, std::memory_order_relaxed);
	instance->gear.store(gear, std::memory_order_relaxed);
	instance->clutch.store(clutch, std::memory_order_relaxed);
	instance->starter.store(starter, std::memory_order_relaxed);
	instance->ignition.store(ignition, std::memory_order_relaxed);

	// Removido: needWake e cv, pois não há thread
}

ENGINE_SIM_API int EngineSim_RenderAudio(void *handle, float *interleavedLR, int frames) {
	if (handle == nullptr || interleavedLR == nullptr || frames <= 0) {
		return 0;
	}

	EngineSimInstance *instance = reinterpret_cast<EngineSimInstance *>(handle);
	const int samplesNeeded = frames;

	{
		std::lock_guard<std::mutex> lock(instance->bufferMutex);

		const int bufferSize = static_cast<int>(instance->audioBuffer.size());
		int buffered = instance->bufferedSamples.load(std::memory_order_relaxed);
		int toRead = std::min(buffered, samplesNeeded);

		int readPos = instance->readPos.load(std::memory_order_relaxed);

		for (int i = 0; i < toRead; ++i) {
			interleavedLR[i] = instance->audioBuffer[readPos];
			readPos = (readPos + 1) % bufferSize;
		}

		instance->readPos.store(readPos, std::memory_order_relaxed);
		instance->bufferedSamples.store(buffered - toRead, std::memory_order_relaxed);

		// Se falta áudio, preenche com zeros (será feito mais abaixo)
		if (toRead < samplesNeeded) {
			std::fill(interleavedLR + toRead, interleavedLR + samplesNeeded, 0.0f);
			instance->bufferUnderruns.fetch_add(1, std::memory_order_relaxed);
		}
	}

	// IMPORTANTE: SEMPRE retorna o número de frames solicitados, nunca 0
	return frames;
}

ENGINE_SIM_API void EngineSim_SetRenderConfig(void *handle, int targetFrames, int maxChunkFrames) {
	if (handle == nullptr) return;
	EngineSimInstance *instance = reinterpret_cast<EngineSimInstance *>(handle);

	int clampedTarget = targetFrames;
	if (clampedTarget < kMinChunkFrames) clampedTarget = kMinChunkFrames;
	if (clampedTarget > instance->sampleRate) clampedTarget = instance->sampleRate; // máximo 1 segundo

	instance->targetFrames.store(clampedTarget, std::memory_order_relaxed);
}

ENGINE_SIM_API int EngineSim_GetBufferedFrames(void *handle) {
	if (handle == nullptr) return 0;
	EngineSimInstance *instance = reinterpret_cast<EngineSimInstance *>(handle);
	// Retornar frames bufferizados (mono - samples = frames)
	return instance->bufferedSamples.load(std::memory_order_acquire);
}

ENGINE_SIM_API int EngineSim_GetUnderrunEvents(void *handle) {
	if (handle == nullptr) return 0;
	return reinterpret_cast<EngineSimInstance *>(handle)->bufferUnderruns.load(std::memory_order_relaxed);
}
ENGINE_SIM_API int EngineSim_GetUnderrunFrames(void *handle) {
	if (handle == nullptr) return 0;
	return 0; // Não trackeamos frames específicos com double buffer
}
ENGINE_SIM_API int EngineSim_GetRingStarveEvents(void *handle) {
	if (handle == nullptr) return 0;
	return 0; // Não aplicável com double buffer
}
ENGINE_SIM_API int EngineSim_GetSynthZeroReadEvents(void *handle) {
	if (handle == nullptr) return 0;
	return 0; // Não aplicável com double buffer
}
ENGINE_SIM_API int EngineSim_GetSynthShortReadEvents(void *handle) {
	if (handle == nullptr) return 0;
	return 0; // Não aplicável com double buffer
}
ENGINE_SIM_API int EngineSim_GetSynthShortFrames(void *handle) {
	if (handle == nullptr) return 0;
	return 0; // Não aplicável com double buffer
}
