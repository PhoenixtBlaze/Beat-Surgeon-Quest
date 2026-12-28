#include "Flow.hpp"

#include "Menu.hpp"
#include "main.hpp"

#include "bsml/shared/BSML.hpp"
#include "bsml/shared/Helpers/creation.hpp"

#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/RectTransform.hpp"

DEFINE_TYPE(BeatSurgeon, MenuFlow);

static Surgeon::Ui::Node Root(UnityEngine::Component* of) { return reinterpret_cast<Surgeon::Ui::Node>(of->get_transform().ptr()); }

void BeatSurgeon::MenuFlow::DidActivate(bool firstActivation, bool, bool) {
    if (!firstActivation) {
        Surgeon::RefreshMenus();
        return;
    }
    showBackButton = true;
    SetTitle("Beat Surgeon", HMUI::ViewController::AnimationType::In);
    auto main = BSML::Helpers::CreateViewController(), cooldowns = BSML::Helpers::CreateViewController();
    Surgeon::Guard("Building the menu", [&]() { Surgeon::Menu::Main(Root(main)); });
    Surgeon::Guard("Building the cooldowns", [&]() { Surgeon::Menu::Cooldowns(Root(cooldowns)); });
    ProvideInitialViewControllers(main, nullptr, cooldowns, nullptr, nullptr);
}

void BeatSurgeon::MenuFlow::BackButtonWasPressed(HMUI::ViewController*) {
    if (_parentFlowCoordinator)
        _parentFlowCoordinator->DismissFlowCoordinator(this, HMUI::ViewController::AnimationDirection::Horizontal, nullptr, false);
}

void Surgeon::RegisterMenus() {
    BSML::Register::RegisterMainMenu<BeatSurgeon::MenuFlow*>("Beat Surgeon", "Let your Twitch chat mess with your gameplay");
    BSML::Register::RegisterGameplaySetupTab("Surgeon", [](UnityEngine::GameObject* self, bool first) {
        Guard("Opening the tab", [&]() {
            if (first)
                Menu::SetupTab(reinterpret_cast<Ui::Node>(self->get_transform().ptr()));
            else
                RefreshMenus();
        });
    });
}
