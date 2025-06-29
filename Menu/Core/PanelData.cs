using UnityEngine;
using TMPro;

[System.Serializable]
public class PanelData
{
    public RectTransform panel;
    public TMP_Text[] textsToType;
    public string[] fullTexts;
    public MenuSlideTransition.SlideDirection slideOutDirection = MenuSlideTransition.SlideDirection.Left;
    public MenuSlideTransition.SlideDirection slideInDirection = MenuSlideTransition.SlideDirection.Right;
}
