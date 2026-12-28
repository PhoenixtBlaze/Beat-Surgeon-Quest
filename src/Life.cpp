#include "Life.hpp"

#include "Account.hpp"
#include "main.hpp"

#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/MonoBehaviour.hpp"
#include "UnityEngine/Object.hpp"
#include "custom-types/shared/macros.hpp"

DECLARE_CLASS_CODEGEN(BeatSurgeon, LifeWatch, UnityEngine::MonoBehaviour) {
    DECLARE_INSTANCE_METHOD(void, OnApplicationPause, bool pause);
    DECLARE_INSTANCE_METHOD(void, OnApplicationQuit);
};

DEFINE_TYPE(BeatSurgeon, LifeWatch);

void BeatSurgeon::LifeWatch::OnApplicationPause(bool pause) {
    Surgeon::Guard("Pausing the app", [pause]() {
        if (pause)
            Surgeon::Account::PauseRewards();
        else
            Surgeon::Account::ResumeRewards();
    });
}

void BeatSurgeon::LifeWatch::OnApplicationQuit() {
    Surgeon::Guard("Leaving the app", []() { Surgeon::Account::PauseRewards(); });
}

void Surgeon::Life::Watch() {
    auto object = UnityEngine::GameObject::New_ctor("BeatSurgeonLife");
    UnityEngine::Object::DontDestroyOnLoad(object);
    object->AddComponent<BeatSurgeon::LifeWatch*>();
}
