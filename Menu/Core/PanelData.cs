using UnityEngine;
using TMPro;

[System.Serializable]
public class PanelData
{
    public RectTransform panel;
    public TMP_Text[] textsToType;
    public string[] fullTexts;

    public PanelSlideTransition.SlideDirection slideOutDirection = PanelSlideTransition.SlideDirection.Left;
    public PanelSlideTransition.SlideDirection slideInDirection = PanelSlideTransition.SlideDirection.Right;

}
