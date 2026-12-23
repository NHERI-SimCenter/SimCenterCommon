#include "SimCenterMapcanvasWidget.h"
#include "QGISVisualizationWidget.h"

#include <qgsmapcanvas.h>
#include <qgsvectorlayer.h>
#include <qgsmaptool.h>
#include <qgslayertreeview.h>
#include <qgslayertree.h>
#include <qgslayertreemodel.h>
#include <qgslayertreelayer.h>
#include <qgisapp.h>
#include <qgslayertreeviewdefaultactions.h>
#include <qgsmaptoolidentifyaction.h>
#include <qgsmaptoolpan.h>
#include <qgsmaptoolselect.h>
#include <qgsmaptoolselectionhandler.h>

#include <QMenu>
#include <QVBoxLayout>
#include <QToolButton>
#include <QSplitter>

namespace
{

// Right-click menu for the legend, built from the public QGIS actions
class LegendMenuProvider : public QgsLayerTreeViewMenuProvider
{
public:
    LegendMenuProvider(QgsLayerTreeView *view, QgsMapCanvas *canvas) : view(view), canvas(canvas) {}

    QMenu *createContextMenu() override
    {
        auto menu = new QMenu;
        auto actions = view->defaultActions();
        auto node = view->currentNode();

        if (node == nullptr)
        {
            menu->addAction(actions->actionAddGroup(menu));
            return menu;
        }

        if (QgsLayerTree::isGroup(node))
        {
            menu->addAction(actions->actionZoomToGroup(canvas, menu));
            menu->addAction(actions->actionAddGroup(menu));
        }
        else
        {
            menu->addAction(actions->actionZoomToLayers(canvas, menu));

            if (qobject_cast<QgsVectorLayer *>(view->currentLayer()))
            {
                menu->addAction(actions->actionZoomToSelection(canvas, menu));
                menu->addAction(actions->actionShowFeatureCount(menu));
            }
        }

        menu->addSeparator();
        menu->addAction(actions->actionMoveToTop(menu));
        menu->addAction(actions->actionMoveToBottom(menu));
        menu->addAction(actions->actionGroupSelected(menu));
        menu->addSeparator();
        menu->addAction(actions->actionRenameGroupOrLayer(menu));
        menu->addAction(actions->actionRemoveGroupOrLayer(menu));

        return menu;
    }

private:
    QgsLayerTreeView *view;
    QgsMapCanvas *canvas;
};

}

SimCenterMapcanvasWidget::SimCenterMapcanvasWidget(const QString &name, QGISVisualizationWidget *mainVisWidget) : theVisualizationWidget(mainVisWidget)
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    //mainLayout->setMargin(0);
    mainLayout->setContentsMargins(0, 0, 0, 0);

    this->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    setWindowTitle(name);
    thisMapCanvas = new QgsMapCanvas();

    mainCanvas = theVisualizationWidget->getMainCanvas();

    thisMapCanvas->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    this->setAcceptDrops(true);
    thisMapCanvas->setAcceptDrops(true);

    auto mainWidget = new QSplitter();
    mainWidget->setContentsMargins(0, 0, 0, 0);
    mainWidget->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);

    mainLayout->addWidget(mainWidget);

    auto layerTreeView = theVisualizationWidget->getLayerTreeView();
    auto model = layerTreeView->layerTreeModel();

    //    rootNode = new QgsLayerTree();
    //    QgsLayerTreeModel *treeModel = new QgsLayerTreeModel(rootNode, this);
    //    treeModel->setFlag( QgsLayerTreeModel::AllowNodeReorder );
    //    treeModel->setFlag( QgsLayerTreeModel::AllowNodeRename );
    //    treeModel->setFlag( QgsLayerTreeModel::ShowLegend );
    //    treeModel->setFlag( QgsLayerTreeModel::AllowNodeChangeVisibility );
    //    treeModel->setFlag( QgsLayerTreeModel::UseTextFormatting );
    //    treeModel->setAutoCollapseLegendNodes( 10 );

    legendTreeView = new QgsLayerTreeView(this);
    // legendTreeView->setStyleSheet("QTreeView::item:hover{background-color:#FFFF00;}");
    legendTreeView->setModel(model);

    auto qGISApp = theVisualizationWidget->getQgis();

    legendTreeView->setMenuProvider( new LegendMenuProvider(legendTreeView, thisMapCanvas));

    connect( legendTreeView, &QAbstractItemView::clicked, this, &SimCenterMapcanvasWidget::layerTreeViewClicked );
    connect( legendTreeView, &QAbstractItemView::doubleClicked, qGISApp, &QgisApp::layerTreeViewDoubleClicked );
    connect( legendTreeView->selectionModel(), &QItemSelectionModel::currentChanged, qGISApp, &QgisApp::updateNewLayerInsertionPoint );
    connect( legendTreeView->selectionModel(), &QItemSelectionModel::selectionChanged,
             qGISApp, &QgisApp::legendLayerSelectionChanged );

    //connect( legendTreeView, &QgsLayerTreeView::currentLayerChanged, qGISApp, &QgisApp::onActiveLayerChanged );
    //    connect( legendTreeView->selectionModel(), &QItemSelectionModel::selectionChanged,
    //             qGISApp, &QgisApp::activateDeactivateMultipleLayersRelatedActions );
    //    connect( legendTreeView->layerTreeModel()->rootGroup(), &QgsLayerTreeNode::addedChildren,
    //             qGISApp, &QgisApp::markDirty );
    //    connect( legendTreeView->layerTreeModel()->rootGroup(), &QgsLayerTreeNode::addedChildren,
    //             qGISApp, &QgisApp::updateNewLayerInsertionPoint );
    //    connect( legendTreeView->layerTreeModel()->rootGroup(), &QgsLayerTreeNode::removedChildren,
    //             qGISApp, &QgisApp::markDirty );
    //    connect( legendTreeView->layerTreeModel()->rootGroup(), &QgsLayerTreeNode::removedChildren,
    //             qGISApp, &QgisApp::updateNewLayerInsertionPoint );
    //    connect( legendTreeView->layerTreeModel()->rootGroup(), &QgsLayerTreeNode::visibilityChanged,
    //             qGISApp, &QgisApp::markDirty );
    //    connect( legendTreeView->layerTreeModel()->rootGroup(), &QgsLayerTreeNode::customPropertyChanged,
    //             qGISApp, [ = ]( QgsLayerTreeNode *, const QString & key )
    //    {
    //        // only mark dirty for non-view only changes
    //        if ( !QgsLayerTreeView::viewOnlyCustomProperties().contains( key ) )
    //            qGISApp->markDirty();
    //    } );

    mainWidget->addWidget(legendTreeView);
    mainWidget->addWidget(thisMapCanvas);

    auto makeSelectTool = [this](QgsMapToolSelectionHandler::SelectionMode mode)
    {
        auto tool = new QgsMapToolSelect(thisMapCanvas);
        tool->setSelectionMode(mode);
        return tool;
    };

    panTool = new QgsMapToolPan(thisMapCanvas);
    identifyTool = new QgsMapToolIdentifyAction(thisMapCanvas);
    selectFeaturesTool = makeSelectTool(QgsMapToolSelectionHandler::SelectSimple);
    selectPolygonTool = makeSelectTool(QgsMapToolSelectionHandler::SelectPolygon);
    selectFreehandTool = makeSelectTool(QgsMapToolSelectionHandler::SelectFreehand);
    selectRadiusTool = makeSelectTool(QgsMapToolSelectionHandler::SelectRadius);

    //connect(this,&SimCenterMapcanvasWidget::handleSelectionFinished,radiusMapToolSelect,&QgsMapToolSelectionHandler::geometryChanged);


    // Now add the splitter handle
    // Note: index 0 handle is always hidden, index 1 is between the two widgets
    QSplitterHandle *handle = mainWidget->handle(1);

    if(handle == nullptr)
    {
        qDebug()<<"Error getting the handle";
        return;
    }

    auto buttonHandle = new QToolButton(handle);
    QVBoxLayout *layout = new QVBoxLayout(handle);
    layout->setSpacing(0);
    //layout->setMargin(0);

    mainWidget->setHandleWidth(15);

    buttonHandle->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    buttonHandle->setDown(false);
    buttonHandle->setAutoRaise(false);
    buttonHandle->setCheckable(false);
    buttonHandle->setArrowType(Qt::RightArrow);
    buttonHandle->setStyleSheet("QToolButton{border:0px solid}; QToolButton:pressed {border:0px solid}");
    buttonHandle->setIconSize(buttonHandle->size());
    layout->addWidget(buttonHandle);

    mainWidget->setStretchFactor(1,2);
}


SimCenterMapcanvasWidget::~SimCenterMapcanvasWidget()
{
    // Delete the tools while the canvas they refer to still exists
    delete panTool;
    delete identifyTool;
    delete selectFeaturesTool;
    delete selectPolygonTool;
    delete selectFreehandTool;
    delete selectRadiusTool;
}


void SimCenterMapcanvasWidget::setMapTool(QgsMapTool *mapTool)
{
    thisMapCanvas->setMapTool(mapTool);
}


QgsMapCanvas *SimCenterMapcanvasWidget::mapCanvas()
{
    return thisMapCanvas;
}


void SimCenterMapcanvasWidget::showLabels(bool show)
{
    Qgis::MapSettingsFlags flags = thisMapCanvas->mapSettings().flags();
    if ( show )
        flags = flags | Qgis::MapSettingsFlag::DrawLabeling;
    else
        flags = flags & ~(int)(Qgis::MapSettingsFlag::DrawLabeling);

    thisMapCanvas->setMapSettingsFlags( flags );
}


void SimCenterMapcanvasWidget::showAnnotations(bool show)
{
    thisMapCanvas->setAnnotationsVisible(show);
}


void SimCenterMapcanvasWidget::clear(void)
{
    currentLayer = nullptr;
    selectedIds.clear();
    deselectedIds.clear();
    //    rootNode->clear();
}


QgsFeatureIds SimCenterMapcanvasWidget::getSelectedIds() const
{
    return selectedIds;
}


QgsMapCanvas *SimCenterMapcanvasWidget::getMainCanvas() const
{
    return mainCanvas;
}


void SimCenterMapcanvasWidget::enableSelectionTool(void)
{
    thisMapCanvas->setMapTool(selectFeaturesTool);
    thisMapCanvas->unsetCursor();
}


void SimCenterMapcanvasWidget::enableIdentifyTool(void)
{
    thisMapCanvas->setMapTool(identifyTool);
}


void SimCenterMapcanvasWidget::enablePolygonSelectionTool(void)
{
    thisMapCanvas->setMapTool(selectPolygonTool);
}


void SimCenterMapcanvasWidget::enableFreehandSelectionTool(void)
{
    thisMapCanvas->setMapTool(selectFreehandTool);
}


void SimCenterMapcanvasWidget::enableRadiusSelectionTool(void)
{
    thisMapCanvas->setMapTool(selectRadiusTool,true);
}


void SimCenterMapcanvasWidget::enablePanTool(void)
{
    thisMapCanvas->setMapTool(panTool);
}


void SimCenterMapcanvasWidget::setCurrentLayer(QgsVectorLayer* layer)
{
    if(currentLayer != nullptr)
        disconnect(currentLayer,&QgsVectorLayer::selectionChanged,this, &SimCenterMapcanvasWidget::selectionChanged);

    currentLayer = layer;
    thisMapCanvas->setCurrentLayer(currentLayer);

    if(layer != nullptr)
        connect(currentLayer,&QgsVectorLayer::selectionChanged,this, &SimCenterMapcanvasWidget::selectionChanged);
}


void SimCenterMapcanvasWidget::selectionChanged(const QgsFeatureIds &selected, const QgsFeatureIds &deselected, bool clearAndSelect)
{
    Q_UNUSED(clearAndSelect);

    if(!selected.isEmpty())
    {
        auto isVectorLayer = dynamic_cast<QgsVectorLayer*>(QObject::sender());

        if(isVectorLayer)
        {
            auto featureIt = isVectorLayer->getFeatures(selected);

            if(showPopUpOnSelection)
                theVisualizationWidget->showFeaturePopUp(featureIt);
        }
    }

    selectedIds = selected;
    deselectedIds = deselected;
}


void SimCenterMapcanvasWidget::layerTreeViewClicked(const QModelIndex &index)
{
    Q_UNUSED(index)

    if (legendTreeView)
    {
        if (QgsMapLayer *layer = legendTreeView->currentLayer())
        {
            QgsVectorLayer *vlayer = qobject_cast<QgsVectorLayer*>(layer);
            this->setCurrentLayer(vlayer);
        }
    }
}


void SimCenterMapcanvasWidget::setShowPopUpOnSelection(bool value)
{
    showPopUpOnSelection = value;
}


void SimCenterMapcanvasWidget::deselectAllTreeItems(void)
{
    auto selectModel = legendTreeView->selectionModel();
    selectModel->clearSelection();
    selectModel->clearCurrentIndex();
}


void SimCenterMapcanvasWidget::handleSelectionFinished(Qt::KeyboardModifiers modifiers)
{
    Q_UNUSED(modifiers)


    //qDebug()<<"Yes";
}



